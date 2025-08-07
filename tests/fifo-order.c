#include "test.h"

#include "wut.h"

#define NUM_THREADS 3

static int x = 0;

void run_t2(void) {
    //STEP 7
    if (x == 2) {
        ++x; //x = 3
    }
    //STEP 8
    wut_exit(2);
}

void run_t1(void) {
    //STEP 5
    if (x == 1) {
        ++x; //x = 2
    }
    //STEP 6
    shared_memory[3] = wut_join(2); // queue: {2, 0}, blocking: 1, running: 2
    //STEP 11
    shared_memory[4] = wut_cancel(2); //error since thread 2 already terminated
    //STEP 12
    if (x == 4) {
        ++x; // x = 5
    } //queue: {1, 0}
}

void test(void) {
    //STEP 0
    wut_init(); //creates t0
    //STEP 1
    shared_memory[1] = wut_create(run_t1); //creates t1
    //STEP 2
    shared_memory[2] = wut_create(run_t2); //creates t2
    //STEP 3
    if (x == 0) {
        ++x; //x = 1
    }
    //STEP 4
    wut_yield(); // queue: {1, 2, 0} -> run t1
    //STEP 9
    if (x == 3) {
        ++x; //x = 4
    }
    //STEP 10
    // queue: {0, 1}
    wut_yield(); //queue: {1, 0} -> runs t1
    //STEP 13
    if (x == 5) {
        ++x; // x = 6
    }
    //STEP 14
    shared_memory[5] = wut_yield();
    //STEP 15   
    shared_memory[0] = x;
}

void check(void) {
    expect(
        shared_memory[0], 6, "threads should be fifo order"
    );
    expect(
        shared_memory[1], 1, "thread 1 should be id 1"
    );
    expect(
        shared_memory[2], 2, "thread 2 should be id 2"
    );
    expect(
        shared_memory[3], 2, "join should return 2"
    );
    expect(
        shared_memory[4], -1, "thread 2 already joined"
    );
    expect(
        shared_memory[5], -1, "final yield should be -1"
    );
}
