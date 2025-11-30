#include "types.h"
#include "stat.h"
#include "user.h"
#include "shm.h"

int main(int argc, char *argv[]){
 int shm= 0;
/*
  //-m flag
  if(argc == 2){
    if(strcmp(argv[1],"-m")==0){
      shm= 1;
    }
    else{
      printf(2,"wrong selection, should be -m %s\n",argv[1]);
      exit();
    }
  }
  else if(argc>2){
    printf(2, "ipcs or ipcs -m for shared memory segments\n");
    exit();
  }
  */
  printf(1,"\nthese are the shared memory segments: \n");
  printf(1,"key     shmid   owner   size    nattch  status\n");

  int seg_found=0;
  for(int shmid=0;shmid< SHMMNI;shmid++){
    struct shmid_ds details;

    if(shmctl(shmid, IPC_STAT,(void*)&details)>=0){
      seg_found= 1;
      int key=details.shm_perm.__key;
      int owner=details.shm_cpid;
      int size=details.shm_segsz;
      int nattch=details.shm_nattch;

      char *status;
      if(nattch>0){
        status="attached";
      }
      else{
        status="free";
      }

      printf(1,"%d      %d      %d      %d      %d      %s\n",key, shmid, owner, size, nattch, status);
    }
  }

  if(!seg_found){
    printf(1,"\nno shared memory segments exist\n");
  }

  printf(1,"\n");
  exit();
}

