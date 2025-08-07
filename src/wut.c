#include "wut.h"

#include <assert.h> // assert
#include <errno.h>  // errno
#include <stdbool.h>
#include <stddef.h>     // NULL
#include <stdio.h>      // perror
#include <stdlib.h>     // reallocarray
#include <string.h>     //memset
#include <sys/mman.h>   // mmap, munmap
#include <sys/queue.h>  // TAILQ_*
#include <sys/signal.h> // SIGSTKSZ
#include <sys/ucontext.h>
#include <ucontext.h>   // getcontext, makecontext, setcontext, swapcontext
#include <valgrind/valgrind.h> // VALGRIND_STACK_REGISTER

// FUNCTION HEADERS


// ERROR CHECKING
static void die(const char *message) {
  int err = errno;
  perror(message);
  exit(err);
}

// ALLOCATES NEW STACK FOR ME, DOES NOT USE HEAP
static char *new_stack(void) {
  char *stack = mmap(NULL, SIGSTKSZ, PROT_READ | PROT_WRITE | PROT_EXEC,
                     MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
  if (stack == MAP_FAILED) {
    die("mmap stack failed");
  }
  // THIS REGISTERS STACK WITH VALGRIND SO PROGRAM DOES NOT EXPLODE
  VALGRIND_STACK_REGISTER(stack, stack + SIGSTKSZ);
  return stack;
}

// UNMAPS STACK FOR ME
static void delete_stack(char *stack) {
  if (munmap(stack, SIGSTKSZ) == -1) {
    die("munmap stack failed");
  }
}

//READY QUEUE
typedef struct queue_entry {
    int id;
    TAILQ_ENTRY(queue_entry) pointers;
} QE;

TAILQ_HEAD(list_head, queue_entry); 
static struct list_head list_head;

// TCB STRUCT
typedef struct Thread_Control_Block {
  int tid;
  int exit_status;
  QE *blocker_thread; //thread that blocks while waiting for specified thread to run
  bool executing;
  bool blocking;
  bool can_be_used;
  ucontext_t context;
} TCB;

int num_threads = 0; // Number of elements added so far
int current_thread = 0;
int id = 0;
TCB *tcb_array;

//EXIT LINK
static ucontext_t exit_link;
static char* exit_stack;

void wut_init() {
  memset(&exit_link, 0, sizeof(exit_link));  // Clear all fields

  // Allocate memory for an array of TCB structs
  TCB *temp = NULL;
  while (temp == NULL){
    temp = calloc(1, sizeof(TCB));
  }
  tcb_array = temp;

  //checks if malloc worked properly
  if (tcb_array == NULL) {
    printf("Memory not allocated.\n");
    return;
  }
  //if it did, create first thread entry
  static ucontext_t t0_ucontext;
  memset(&t0_ucontext, 0, sizeof(t0_ucontext));  // Clear all fields

  tcb_array[current_thread].tid = current_thread;
  tcb_array[current_thread].executing = true;
  tcb_array[current_thread].context = t0_ucontext;
  tcb_array[current_thread].exit_status = -1; //alive
  tcb_array[current_thread].blocking = false; 
  tcb_array[current_thread].blocker_thread = NULL; 
  tcb_array[id].can_be_used = false; 
  
  num_threads++;
  
  //init head of list
  TAILQ_INIT(&list_head);
  assert(TAILQ_EMPTY(&list_head));

  //first entry in queue
  // Allocate memory for queue entry
  QE *e = NULL;
  while (e == NULL){
    e = (QE*)calloc(1, sizeof(QE));
  }
  e -> id = current_thread;
  TAILQ_INSERT_TAIL(&list_head, e, pointers);
  
  //creates new stack for t1
  static char* t0_stack; 
  t0_stack = new_stack();

  getcontext(&tcb_array[current_thread].context);
  tcb_array[current_thread].context .uc_stack.ss_sp = t0_stack; //assigns stack
  tcb_array[current_thread].context .uc_stack.ss_size = SIGSTKSZ; //size of stack
  
}

// You should return the id of the currently executing thread.
int wut_id(void) {
  //printf("Entered id\n");
    for (int i = 0; i < num_threads; ++i) {
        if (tcb_array[i].executing)
        return tcb_array[i].tid;
    }
  return 0;
}

int wut_create(void (*run)(void)) { 

    int unused_id = -1;
    for (int i = 0; i < num_threads; ++i) {
        if (tcb_array[i].can_be_used){
          unused_id = i;
          break;
        }
    }

    if (unused_id == -1){ //need to create a new array element
      //resizes array to accomodate for newly created thread
      num_threads++;
      
      TCB *temp = NULL;
      while (temp == NULL){
        temp = realloc(tcb_array, num_threads * sizeof(TCB));
      }
      tcb_array = temp;

      current_thread++; //update the current thread
      id = current_thread;
    }
    else{
      id = unused_id;//just use old element
    }

    //printf("id is: %d\n", id);

    //creates new stack for t1
    static char* t1_stack; 
    t1_stack = new_stack();
    
    //sets context to restore back to
    static ucontext_t t1_ucontext;
    memset(&t1_ucontext, 0, sizeof(t1_ucontext));  // Clear all fields
    

    //if it did, create first thread entry
    tcb_array[id].tid = id; //set its id
    tcb_array[id].executing = false; //set current thread to executing
    tcb_array[id].context = t1_ucontext; 
    tcb_array[id].exit_status = -1; //alive
    tcb_array[id].blocking = false;
    tcb_array[id].blocker_thread = NULL; 
    tcb_array[id].can_be_used = false;

    if (getcontext(&tcb_array[id].context) == -1) { 
      perror("getcontext"); 
      return EXIT_FAILURE; 
    }
    
    tcb_array[id].context.uc_stack.ss_sp = t1_stack; //assigns stack
    tcb_array[id].context.uc_stack.ss_size = SIGSTKSZ; //size of stack
    tcb_array[id].context.uc_link = &exit_link; //implicitly calls exit

    
    //wut_exit initializer
    exit_stack = new_stack();
    getcontext(&exit_link);
    exit_link.uc_stack.ss_sp = exit_stack;
    exit_link.uc_stack.ss_size = SIGSTKSZ;
    makecontext(&exit_link,  (void (*)(void)) wut_exit,  1, 0); 



    //subsequent queue entries
    QE *e = NULL;
    while (e == NULL){
      e = (QE*)calloc(1, sizeof(QE));
    }
    e -> id = id;
    TAILQ_INSERT_TAIL(&list_head, e, pointers);

    //t1 will now execute this run function
    makecontext(
        &tcb_array[id].context, // The ucontext to use, it must be initialized with * getcontext
        (void (*)(void)) run, /* The function to start executing */
        0
    ); 

    return tcb_array[id].tid; 
}

int wut_cancel(int id) {
  printf("Entered cancel\n");

  QE *first_elem = TAILQ_FIRST(&list_head); //top of queue
  if (tcb_array[id].exit_status != -1 || first_elem->id == id){ //not alive or trying to call cancel on itself
    printf("error in cancel\n");
    return -1;
  }

  QE *elem;
  TAILQ_FOREACH(elem, &list_head, pointers) { 
    if (elem->id == id){
      TAILQ_REMOVE(&list_head, elem, pointers);
    }
  }

  if (tcb_array[id].blocker_thread != NULL){
    tcb_array[tcb_array[id].blocker_thread->id].blocking = false;
    TAILQ_INSERT_TAIL(&list_head, tcb_array[id].blocker_thread, pointers); //add back to queue now that the guy that it was waiting on is terminated
  }

  //set exit status & deleting stack so no mem leak
  tcb_array[id].exit_status = 128;
  delete_stack(tcb_array[id].context.uc_stack.ss_sp);
  TAILQ_FOREACH(elem, &list_head, pointers) { 
    if (elem->id ==id)
      free(elem);
  }

  return 0;
}

int wut_join(int id) {

  QE *elem;
  QE *first_elem = TAILQ_FIRST(&list_head); //top of queue
  QE *next_elem = TAILQ_NEXT(first_elem, pointers); //next element in queue
  //checks if calling thread is already waiting on something or if its trying to wait on itself
  if (tcb_array[first_elem->id].blocking || first_elem->id == id || id >= num_threads || id < 0){
    return -1;
  }

  if (tcb_array[id].exit_status == -1){ //if not already terminated
    
    //if neither are true, then it cant wait on anything other than id thread
    tcb_array[first_elem->id].blocking = true;
    tcb_array[id].blocker_thread = first_elem; 
    //remove calling thread from top of quque until specicied thread terminates
    tcb_array[first_elem->id].executing = false; 
    TAILQ_REMOVE(&list_head, first_elem, pointers);

    tcb_array[id].executing = true; //new executing thread

    //printf("time to swap context\n");
    //save context of calling thread & restore context of id thread
    swapcontext(&tcb_array[first_elem->id].context, &tcb_array[next_elem->id].context);
    
    TAILQ_FOREACH(elem, &list_head, pointers) { 
      if (elem->id == first_elem->id){ //if we've already reinserted head dont reinsert again
        return tcb_array[id].exit_status; //return exit status of terminated thread
      }
    }
    TAILQ_INSERT_TAIL(&list_head, first_elem, pointers); //reinserts calling thread to back of queue

    tcb_array[first_elem->id].blocking = false; //no longer blocking now that id thread is terminated
    tcb_array[id].blocker_thread = NULL; 
  }

  
  //deleting stack so no mem leak
  delete_stack(tcb_array[id].context.uc_stack.ss_sp);
  TAILQ_FOREACH(elem, &list_head, pointers) { 
    if (elem->id ==id)
      free(elem);
  }
  tcb_array[id].can_be_used = true;

  return tcb_array[id].exit_status; //return exit status of terminated thread

}

int wut_yield() {

  QE *first_elem = TAILQ_FIRST(&list_head);
  QE *next_elem = TAILQ_NEXT(first_elem, pointers);

  // Check if swapping is needed (if the queue has less than two elements, we skip swapping)
  if (first_elem && next_elem && first_elem != next_elem) {
      // Set first element to end of list & second to head
      TAILQ_REMOVE(&list_head, first_elem, pointers);
      TAILQ_INSERT_TAIL(&list_head, first_elem, pointers); //WILL PROB HAVE TO ADD AFTER SWAP CONTEXT

      tcb_array[first_elem->id].executing = false; //set original top thread to not executing
      tcb_array[next_elem->id].executing = true; //set next thread to executing

      if (next_elem->id != 0)
        swapcontext(&tcb_array[first_elem->id].context, &tcb_array[next_elem->id].context);
      
      return 0;
  }

  return -1;
}

void wut_exit(int status) {

  QE *first_elem = TAILQ_FIRST(&list_head); //first elem in queue
  QE *next_elem = TAILQ_NEXT(first_elem, pointers); //next elem in queue

  tcb_array[first_elem->id].executing = false; //set current thread to executing
  tcb_array[first_elem->id].exit_status = status &= 0xFF; //set exit status
  TAILQ_REMOVE(&list_head, first_elem, pointers); //removes head of queue

  
  QE *blocking_thread = NULL;
  if (tcb_array[first_elem->id].blocker_thread != NULL){
    blocking_thread = tcb_array[first_elem->id].blocker_thread; //save thread that is blocking until current thread returns
  }
  

  // Check if swapping is needed (if the queue has less than two elements, we skip swapping)
  if (first_elem && next_elem && blocking_thread == NULL) {
      tcb_array[next_elem->id].executing = true; //set current thread to executing
      // Swap the context to the next thread
      swapcontext(&tcb_array[first_elem->id].context, &tcb_array[next_elem->id].context);
  }
  else if (first_elem && next_elem && blocking_thread != NULL){
      tcb_array[next_elem->id].executing = true; //set current thread to executing
      // Swap the context to the next thread
      TAILQ_INSERT_TAIL(&list_head, blocking_thread, pointers); //add so knows to return back here when the next guy ends
      swapcontext(&tcb_array[first_elem->id].context, &tcb_array[next_elem->id].context);
  }
  else if (blocking_thread != NULL){ //not in queue but waiting for exit to be called so rejoin after
      //tcb_array[blocking_thread].executing = true; //set current thread to executing
      swapcontext(&tcb_array[first_elem->id].context, &tcb_array[blocking_thread->id].context);
  }
  else {
    free(tcb_array);
    exit(0); //if no other proc in queue & none blocking
  }

}
