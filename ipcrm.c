#include "types.h"
#include "stat.h"
#include "user.h"
#include "shm.h"
int main(int argc, char *argv[]){
  struct shmid_ds info;
  printf(1,"\nipcrm command: use -m for shmid, -M for key, and -a to remove all segments.\n");
 
  if(argc < 2){
    printf(2,"wrong usage for ipcrm. try one of: -m id, -M key, or -a\n");
    exit();
  }
 
  // remove all segments
  if(strcmp(argv[1], "-a") == 0){
    int removed = 0;
    for(int i= 0;i< SHMMNI;i++){
      if(shmctl(i, IPC_STAT, &info) >= 0){
        if(shmctl(i, IPC_RMID, 0) >= 0){
          removed++;
        }
      }
    }
    printf(1,"removed %d shared memory segments\n", removed);
    exit();
  }
 
  int shmid = -1;
 
  // remove by shmid (-m)
  if(strcmp(argv[1], "-m") == 0){
    if(argc < 3){
      printf(2, "shmid not provided\n");
      exit();
    }
    shmid = atoi(argv[2]);
  }
  // remove by key (-M)
  else if(strcmp(argv[1], "-M") == 0){
    if(argc < 3){
      printf(2, "key not provided\n");
      exit();
    }
    int key = atoi(argv[2]);
   
    // search for matching key
    int found = 0;
    for(int i = 0; i < SHMMNI; i++){
      if(shmctl(i, IPC_STAT, &info) >= 0){
        if(info.shm_perm.__key == key){
          shmid = i;
          found = 1;
          break;
        }
      }
    }
   
    if(!found){
      printf(2, "no such segment with key %d\n", key);
      exit();
    }
  }
  else{
    printf(2, "you have entered an incorrect option\n");
    exit();
  }
 
  // validate shmid
  if(shmid < 0 || shmid >= SHMMNI){
    printf(2, "invalid shmid %d\n", shmid);
    exit();
  }
 
  // check if segment exists
  if(shmctl(shmid, IPC_STAT, &info) < 0){
    printf(2, "segment %d does not exist\n", shmid);
    exit();
  }
 
  // actually remove the selected segment
  if(shmctl(shmid, IPC_RMID, 0) < 0){
    printf(2, "failed to remove segment %d\n", shmid);
    exit();
  }
 
  printf(1, "segment %d removed (key=%d)\n", shmid, info.shm_perm.__key);
  exit();
}
