#include "wut.h"

#include <stdio.h>

/* Do not modify this function, you should call this to check for any value
   you want to inspect from the solution. */
int shared_memory[10];

void check(int value, const char* message) {
    printf("Check: %d (%s)\n", value, message);
}

int x=100;

void t3_run(void) {
    x = x+1;
}

void t2_run(void) {
    int id3 = wut_create(t3_run); 
    shared_memory[3] = id3;
    check(shared_memory[3], "id of the created thread should be 3");

    shared_memory[6] = wut_join(id3);
    check(shared_memory[6], "t2 should join t3 with status 0");

    x = x + 1;
}

void t1_run(void) {
    int id2 = wut_create(t2_run);
    shared_memory[2] = id2;
    check(shared_memory[2], "id of the created thread should be 2");

    x = x + 1;
}


int main(void) {
    wut_init();

    shared_memory[0] = wut_id();
    check(shared_memory[0], "wut_id of the main thread should be 0");

    int id1 = wut_create(t1_run);
    shared_memory[1] = id1;
    check(shared_memory[1], "id of the created thread should be 1");

    shared_memory[4] = wut_join(id1);
    check(shared_memory[4], "main thread should join with status 0");

    shared_memory[5] = wut_yield();
    check(shared_memory[5],"main thread should yield with status 0");

    shared_memory[7] = wut_yield();
    check(shared_memory[7], "main thread should yield with status 0");

    shared_memory[8] = x;
    check(shared_memory[8], "final value of x should be 103");
} 
