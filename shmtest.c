#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h"
#include "shm.h"

//basic implementation of shmget for shmat testing
void shmget_for_shmat_testing(void)
{
  printf(1, "minimal implementation shmget for shmat testing ");

  int id1=shmget(1234, 4096, IPC_CREAT | 0666);
  if(id1<0){
    printf(1,"creation failed\n");
    return;
  }

  int id2=shmget(1234, 4096, IPC_CREAT | 0666);
  if(id2!=id1){
    printf(1,"different id for same key\n");
    return;
  }

  int id3=shmget(1234, 4096, IPC_CREAT | IPC_EXCL);
  if(id3>= 0){
    printf(1, "IPC_EXCL should fail\n");
    return;
  }

  shmctl(id1, IPC_RMID, 0);
  printf(1,"cleaned up\n");
}

//testing bidirectional communication bw parent and child
void shmat_parent_child_test(void){
  printf(1,"testing attachment of parent and child to the same segment\n");

  int id=shmget(1, 4096, IPC_CREAT);
  if(id< 0){
    printf(1,"shmget failed.\n");
    return;
  }

  char *p=(char*)shmat(id, 0, 0);
  if(p == (char*)-1){
    printf(1, "shmat parent fails\n");
    return;
  }

  strcpy(p,"hello child");

  int pid=fork();
  if(pid<0){
    printf(1,"fork failed\n");
    return;
  }

  if(pid == 0){
    // child
    char *c=(char*)shmat(id, 0, 0);
    if(c==(char*)-1){
      printf(1,"shmat child fails\n");
      exit();
    }

    if(strcmp(c,"hello child") == 0){
      printf(1,"child read parent\n");
    }
    else{
      printf(1,"child reads wrong data\n");
    }
    
    strcpy(c,"hello parent");
    exit();
  }

  // parent
  wait();

  if(strcmp(p,"hello parent") == 0){
    printf(1,"parent read child\n");
  }
  else{
    printf(1,"parent reads wrong data\n");
  }
}

//testing if attaching the same segment twice gives the same va
void shm_double_attach_test(void){
  printf(1,"testing double attachment of a segment\n");

  int id=shmget(3, 4096, IPC_CREAT);
  if(id<0){
    printf(1,"shmget fails\n");
    return;
  }

  char *a=(char*)shmat(id, 0, 0);
  char *b=(char*)shmat(id, 0, 0);

  if(a==(char*)-1 || b==(char*)-1){
    printf(1, "shmat fails\n");
    return;
  }

  if(a == b){
    printf(1, "both attaches return the same address\n");
  }
  else{
    printf(1,"attaches return different addresses. failed.\n");
  }
}

//test to ensure that diff memory segments never map to the same addresss
void shm_diff_seg_addr(void){
  printf(1, "testing out two diff segments mapping locations\n");

  int id1=shmget(10, 4096, IPC_CREAT);
  int id2= shmget(11, 4096, IPC_CREAT);

  if(id1 < 0 || id2 < 0){
    printf(1,"shmget fails\n");
    return;
  }

  char *a=(char*)shmat(id1, 0, 0);
  char *b=(char*)shmat(id2, 0, 0);

  if(a==(char*)-1 || b==(char*)-1){
    printf(1,"shmat fails\n");
    return;
  }

  if(a != b){
    printf(1, "got two different shared memory addresses\n");
  }
  else{
    printf(1, "diff segments mapped to same address. failure\n");
  }
}

//tests if a single segment is detached 
void shmdt_test(void){
  printf(1, "testing out the basic functionality of shmdt\n");

  int id=shmget(100, 4096, IPC_CREAT);
  char *addr=(char*)shmat(id,0,0);
  
  strcpy(addr,"test data");

  if(shmdt((void*)addr)<0){
    printf(1,"shmdt has failed\n");
    return;
  }
  printf(1, "detached successfully\n");
}

//does detachment and reattachment erase data
void shmdt_detach_reattach(void){
  printf(1, "testing out detachment and then reattachment\n");

  int id=shmget(101, 4096, IPC_CREAT);
  
  char *addr1=(char*)shmat(id,0, 0);
  strcpy(addr1,"hello");
  shmdt((void*)addr1);

  char *addr2=(char*)shmat(id,0, 0);
  
  if(strcmp(addr2, "hello") == 0){
    printf(1, "data has been retained correctly\n");
  } 
  else{
    printf(1, "hello has been lost\n");
  }
  shmdt((void*)addr2);
}

//if you detach a child, parent's shm contents undisrupted
void shmdt_child(void){
  printf(1, "trying to detach child\n");

  int id=shmget(102, 4096, IPC_CREAT);
  char *p=(char*)shmat(id,0, 0);
  strcpy(p,"child test");

  int pid=fork();
  if(pid==0){
    char *c=(char*)shmat(id,0, 0);
    shmdt((void*)c);
    exit();
  }

  wait();

  if(strcmp(p, "child test") == 0){
    printf(1,"parent still has access\n");
  } 
  else{
    printf(1,"parent doesn't have access\n");
  }

  shmdt((void*)p);
}

//shm mappings auto cleaned on child's exits
void shmdt_auto_cleanup(void){
  printf(1,"testing exit cleanup\n");

  int id=shmget(103, 4096, IPC_CREAT);

  int pid=fork();
  if(pid==0){
    char *c=(char*)shmat(id,0, 0);
    strcpy(c,"exiting");
    // exit without calling shmdt
    exit();
  }

  wait();

  char *p=(char*)shmat(id,0, 0);
  if(strcmp(p, "exiting") == 0){
    printf(1,"automatic cleanup works\n");
  } 
  else{
    printf(1, "didn't automatic cleanup\n");
  }
  shmdt((void*)p);
}


// does kernel give the right metadata?
void shmctl_stat_test(void){
  printf(1,"shmctl ipc_stat test\n");

  int id=shmget(200,4096,IPC_CREAT | 0666);
  struct shmid_ds x;

  if(shmctl(id, IPC_STAT, &x)<0){
    printf(1,"ipc_stat failed\n");
    return;
  }

  if(x.shm_segsz!= 4096 || x.shm_perm.__key!=200){
    printf(1,"wrong values of metadata returned\n");
    return;
  }

  printf(1,"consistent metadata\n");

  //clean up the seg
  shmctl(id,IPC_RMID,0);
}


// is metadata updated correctly?
void shmctl_set_test(void){
  printf(1, "ipc_set test\n");

  int id=shmget(201,4096,IPC_CREAT | 0666);
  struct shmid_ds x;

  //current metadata
  shmctl(id, IPC_STAT, &x);

  //modify perm bit
  x.shm_perm.mode = 0644;

  if(shmctl(id, IPC_SET, &x) < 0){
    printf(1,"ipc_set fails\n");
    return;
  }

  struct shmid_ds checker;
  shmctl(id, IPC_STAT, &checker);

  // check if the perm bits actually changed
  if(checker.shm_perm.mode != 0644){
    printf(1,"perm mode didn't get updated\n");
    return;
  }

  printf(1,"ipc_set worked\n");

  //clean up
  shmctl(id,IPC_RMID,0);
}

// removes physical pages
void shmctl_rmid_test(void){
  printf(1,"ipc_rmid test\n");

  //new segment, hasn't been attached to anything yet. remove directly
  int id1= shmget(300,4096,IPC_CREAT);
  shmctl(id1,IPC_RMID,0);

  //can't attach to removed segment 
  if(shmat(id1,0,0)!= (char*)-1){
    printf(1,"can still attach post rmid, failure\n");
    return;
  }
  printf(1,"can't attach post rmid\n");


  // currently attached process
  int id2=shmget(301,4096,IPC_CREAT);
  char *p=(char*)shmat(id2,0,0);
  strcpy(p,"rmid_test");

  //marked for deletion and still usable
  shmctl(id2,IPC_RMID,0);

  if(strcmp(p,"rmid_test") != 0){
    printf(1,"data inconsistency after rmid\n");
    return;
  }

  printf(1,"data retained post rmid\n");
  shmdt(p);
  printf(1,"ipc_rmid test passes\n");
}


int main(int argc, char *argv[])
{
  shmget_for_shmat_testing();
  shmat_parent_child_test();
  shm_double_attach_test();
  shm_diff_seg_addr();
  shmdt_test();
  shmdt_detach_reattach();
  shmdt_child();
  shmdt_auto_cleanup();
  shmctl_stat_test();
  shmctl_set_test();
  shmctl_rmid_test();

  exit();
}
