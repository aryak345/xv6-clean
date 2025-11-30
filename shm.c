#include "shm.h"
#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h" 
#include "mmu.h" 
#include "proc.h"
#include "x86.h"

struct shm_table shm_table;

void shm_init(void){
  initlock(&shm_table.lock, "shm_table");
  acquire(&shm_table.lock);

  for(int i= 0; i< SHMMNI; i++){
    struct shm_segment *seg= &shm_table.segments[i];

    seg->used= 0;
    seg->shmid= i;
    seg->key= 0;
    seg->size= 0;
    seg->npages=0;
    seg->ds.shm_perm.__key=0;
    seg->ds.shm_perm.mode= 0;
    seg->ds.shm_segsz=0;
    seg->ds.shm_cpid= -1;
    seg->ds.shm_lpid= -1;
    seg->ds.shm_nattch=0;

    for(int j= 0; j< MAX_SHM_PAGES; j++){
      seg->pa_list[j]=0;
    }
  }
  cprintf("shm table is now initialised\n");
  release(&shm_table.lock);
}

int shmget(int key,int size,int shmflg){
  acquire(&shm_table.lock);

  int index_found= -1;
  int index_freeslot= -1;

  if(size<= 0 || size > (MAX_SHM_PAGES * PGSIZE)){
    release(&shm_table.lock);
    return -EINVAL;
  }

  for(int i=0;i < SHMMNI;i++){
    struct shm_segment *seg= &shm_table.segments[i];
    if(seg->used){
      if(seg->key == key){
        index_found= i;
        break;
      }
    }
    else{
      if(index_freeslot == -1){
        index_freeslot= i;
      }
    }
  }

  //existing segment found
  if(index_found != -1){
    struct shm_segment *seg = &shm_table.segments[index_found];

    //user wants to create, but it already exists
    if((shmflg & IPC_CREAT) && (shmflg & IPC_EXCL)){
      release(&shm_table.lock);
      return -EEXIST;
    }

    //requested larger size than existing
    if(size > seg->ds.shm_segsz){
      release(&shm_table.lock);
      return -EINVAL;
    }

    release(&shm_table.lock);
    return seg->shmid;
  }

  // segment doesnt exist, but no request to create either
  if((shmflg & IPC_CREAT)==0){
    release(&shm_table.lock);
    return -ENOENT;
  }

  //no free slots
  if(index_freeslot == -1){
    release(&shm_table.lock);
    return -ENOSPC;
  }

  //make a new segment
  struct shm_segment *newseg = &shm_table.segments[index_freeslot];
  int rounded_size=PGROUNDUP(size);
  int npages= rounded_size/PGSIZE;

  newseg->used= 1;
  newseg->key=key;
  newseg->shmid= index_freeslot;
  newseg->size=rounded_size;
  newseg->npages= npages;
  newseg->ds.shm_segsz=size;
  newseg->ds.shm_perm.__key= key;
  newseg->ds.shm_perm.mode= shmflg & 0777;
  newseg->ds.shm_cpid= myproc()->pid;
  newseg->ds.shm_lpid= -1;
  newseg->ds.shm_nattch=0;

  //phys addresses are empty as of now
  for(int i = 0; i < npages; i++){
    newseg->pa_list[i] = 0;
  }

  release(&shm_table.lock);
  return newseg->shmid;
}

void* shmat(int shmid, void *shmaddr, int shmflg){
  struct proc *p = myproc();
  if(!p || shmid < 0 || shmid >= SHMMNI)
    return (void*)-1;


  acquire(&shm_table.lock);

  struct shm_segment *seg= &shm_table.segments[shmid];
  if(!seg->used){ //not yet allocated, no attachment till allotment 
    release(&shm_table.lock);
    return (void*)-1;
  }

  // fixed va slot for this segment
  uint base=SHM_BASE+ shmid * MAX_SHM_PAGES * PGSIZE;
  uint end=base +seg->npages * PGSIZE;

  // dont let shm get into kernel space
  if(end>KERNBASE){
    release(&shm_table.lock);
    return (void*)-1;
  }

  //check if already mapped correctly
  
  int already_mapped=1;
  for(int i=0;i< seg->npages;i++){
    uint va= base + i * PGSIZE;
    pte_t *pte= walkpgdir(p->pgdir,(char*)va, 0);
    
    //pte missing or page not present, mapping is incomplete
    if(!pte || !(*pte & PTE_P)){
      already_mapped = 0;
      break;
    }
    
    //check if mapped to the right physical page for that shm seg
    if(seg->pa_list[i] != 0){
      uint phy_page_addr= PTE_ADDR(*pte);
      if(phy_page_addr != seg->pa_list[i]){ // mapped something else only here
        release(&shm_table.lock);
        return (void*)-1;
      }
    }
  }

//post fork or earlier shmat call
if(already_mapped && seg->pa_list[0] != 0){
    release(&shm_table.lock);
    return (void*)base;
}

 
 //first time attachment - allocate physical pages
  if(seg->pa_list[0] == 0){
    for(int i=0;i< seg->npages;i++){
      char *pa= kalloc();
      if(!pa){//rollback in case of midway fail
        for(int j = 0; j < i; j++){
          kfree((char*)P2V(seg->pa_list[j]));
          seg->pa_list[j] = 0;
        }
        release(&shm_table.lock);
        return (void*)-1;
      }
      memset(pa, 0, PGSIZE);
      seg->pa_list[i] = V2P(pa);
    }
  }


  //actual mapping
  for(int i=0;i< seg->npages;i++){
    uint va= base + i * PGSIZE;
    uint pa=seg->pa_list[i];

    if(mappages(p->pgdir,(char*)va,PGSIZE,pa,PTE_W | PTE_U) < 0){
      // unmap pte without touching the physical pages
      for(int j = 0; j < i; j++){
        pte_t *pte = walkpgdir(p->pgdir, (char*)(base+j * PGSIZE), 0);
        if(pte && (*pte & PTE_P))
          *pte = 0; //mapping removed
      }
      lcr3(V2P(p->pgdir)); //reload cr3 to reset tlb
      release(&shm_table.lock);
      return (void*)-1;
    }
  }

  seg->ds.shm_nattch++;
  seg->ds.shm_lpid = p->pid;

  release(&shm_table.lock);
  return (void*)base; //starting va of shm seg
}

int shmdt(void* shmaddr){
  struct proc *p = myproc();
  
  //valid process and page dir
  if(!p || !p->pgdir){
    return -1;
  }

  //page-aligned address
  if((uint)shmaddr % PGSIZE != 0)
    return -1;

  uint addr=(uint)shmaddr;

  //address must be in the shared memory region
  if(addr<SHM_BASE || addr>= SHM_BASE + (SHMMNI * MAX_SHM_PAGES * PGSIZE)){
    return -1;
  }

  acquire(&shm_table.lock);

  int shmid=-1;
  uint base=0;
  
  //find the segment acc to its fixed slot
  for(int i=0;i<SHMMNI;i++){
    base= SHM_BASE+ i * MAX_SHM_PAGES * PGSIZE;
    if(addr==base){
      shmid=i;
      break;
    }
  }

  //no matching segment
  if(shmid== -1){
    release(&shm_table.lock);
    return -1;
  }

  struct shm_segment *seg=&shm_table.segments[shmid];
  
  //gotta be used to actually detach
  if(!seg->used){
    release(&shm_table.lock);
    return -1;
  }

  //mapped or not
  int mapped= 0;
  for(int i=0;i< seg->npages;i++){
    uint va= base + i * PGSIZE;
    pte_t *pte= walkpgdir(p->pgdir, (char*)va, 0);

    if(pte && (*pte & PTE_P)){
      mapped= 1;
      break;
    }
  }

  //attached, to detach
  if(!mapped){
    release(&shm_table.lock);
    return -1;
  }

  // remove pte
  for(int i = 0; i < seg->npages; i++){
    uint va = base + i * PGSIZE;
    pte_t *pte = walkpgdir(p->pgdir, (char*)va, 0);
    if(pte && (*pte & PTE_P)){
      *pte = 0;
    }
  }

  //fix inconsistencies in tlb
  lcr3(V2P(p->pgdir));

  if(seg->ds.shm_nattch > 0){
    seg->ds.shm_nattch--;
  }

  seg->ds.shm_lpid = p->pid;
  release(&shm_table.lock);
  return 0;
}

int shmctl(int shmid, int cmd, void *buf){
  if(shmid<0 || shmid>=SHMMNI){
    return -1;
  }
  
  acquire(&shm_table.lock);
  struct shm_segment *seg=&shm_table.segments[shmid];

  //segment should exist
  if(!seg->used){
    release(&shm_table.lock);
    return -1;
  }
  
  struct shmid_ds *b = (struct shmid_ds*) buf;
  if(cmd == IPC_RMID){
    //nothing attached
    if(seg->ds.shm_nattch== 0){
      for(int i=0;i < seg->npages;i++){
        if(seg->pa_list[i]){
          kfree((char*)P2V(seg->pa_list[i]));
          seg->pa_list[i] = 0;
        }
      }

      //clearing out all metadata and info stored
      seg->used = 0;
      seg->key = 0;
      seg->size = 0;
      seg->npages = 0;
      seg->ds.shm_segsz  = 0;
      seg->ds.shm_cpid   = -1;
      seg->ds.shm_lpid   = -1;
      seg->ds.shm_nattch = 0;
      seg->ds.shm_perm.__key = 0;
      seg->ds.shm_perm.mode  = 0;
    } 
    else{
      cprintf("segment %d is still attached. we will mark for deletion, when detached will be freed\n", shmid);
    }

    release(&shm_table.lock);
    return 0;
  }

  else if(cmd == IPC_STAT){
    //valid pointer needed
    if(buf==0){
      release(&shm_table.lock);
      return -1;
    }

    //fill with correct metadata
    b->shm_perm.__key=seg->ds.shm_perm.__key;
    b->shm_perm.mode=seg->ds.shm_perm.mode;
    b->shm_segsz=seg->ds.shm_segsz;
    b->shm_cpid=seg->ds.shm_cpid;
    b->shm_lpid=seg->ds.shm_lpid;
    b->shm_nattch=seg->ds.shm_nattch;

    release(&shm_table.lock);
    return 0;
  }

  else if(cmd == IPC_SET){
    if(buf==0){
      release(&shm_table.lock);
      return -1;
    }

    //modify perm bits to rwx
    seg->ds.shm_perm.mode=b->shm_perm.mode & 0777;
    
    release(&shm_table.lock);
    return 0;
  }
  
  release(&shm_table.lock);
  return -1;
}

