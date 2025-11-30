#include "types.h"      
#include "param.h"
#include "spinlock.h"

#define SHMMNI 16//System-wide  limit  on the number of shared memory segments
#define MAX_SHM_PAGES 256 //max number of pages per segment (1024*4KB=4MB)
#define SHM_BASE 0x60000000 //heaplimit to kernbase

//permission and flag bits
#define IPC_CREAT  01000 // create if key doesn't exist
#define IPC_EXCL   02000 // fails if the key exists

//error codes
#define EEXIST 1
#define EINVAL 2
#define ENOENT 3
#define ENOSPC 4

#define IPC_RMID 0
#define IPC_STAT 1
#define IPC_SET  2

struct ipc_perm {
  int __key; // Key supplied to shmget(2)
  int mode; // Permissions + SHM_DEST and SHM_LOCKED flags
};

struct shmid_ds {
  struct ipc_perm shm_perm; // Ownership and permissions 
  uint shm_segsz; // Size of segment (bytes)
  int shm_cpid; // PID of creator
  int shm_lpid; // PID of last shmat(2)/shmdt(2) 
  int shm_nattch; // No. of current attaches
};

struct shm_segment{
  int key; // identifier for a segment
  int shmid; // index in shm_table
  int size; // requested size in bytes
  int used; // 1 if allocated, 0 if available
  int npages; // number of pages allocated for segment 
  uint pa_list[MAX_SHM_PAGES]; // physical address of pages of the shm segment
  struct shmid_ds ds; // metadata of segment
};

struct shm_table{
  struct spinlock lock; //synchronization maintained
  struct shm_segment segments[SHMMNI]; //all possible segments in system
};

void shm_init(void);
int shmget(int key, int size, int flags);
void* shmat(int shmid, void *shmaddr, int shmflg);
int shmdt(void* shmaddr);
int shmctl(int shmid, int cmd, void* buf);

