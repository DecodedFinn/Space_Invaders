#include <stddef.h>
#include "screen.h"

typedef void (*print_func_t)(const char* str);
typedef void (*clear_screen_func_t)(void);

void print(const char* str) {
    print_func_t print_at_4abe = (print_func_t)0x389E;
    print_at_4abe(str);
}

void clear_screen(void) {
    clear_screen_func_t ClearScreen = (clear_screen_func_t)0x48E2;
    ClearScreen();
}

void InitIO(short device_code, short value) {
    __asm__ volatile (
        "move.w %[v], -(%%sp)\n\t"
        "move.w %[d], -(%%sp)\n\t"
        "jsr 0x3BCE\n\t"
        "addq.l #4, %%sp\n\t"
        :
        : [d] "d" (device_code), [v] "d" (value)
        : "memory"
    );
}

char ReadSerialUserInput(void) {
    char result;
    void (*func_ptr)(void) = (void(*)(void))0x39D6; // put your actual function address here

    asm volatile (
        "move.l %1, %%a0\n\t"  // load function pointer into a0
        "jsr (%%a0)\n\t"       // call function via a0
        "move.b %%d7, %0\n\t"  // move result from d7 to output variable
        : "=r" (result)        // output in any register
        : "r" (func_ptr)       // input function pointer in any register
        : "a0", "d7", "memory" // clobbered registers
    );
    return result;
}

uint32_t ReadButtons(void) {
    uint32_t result;
    void (*func_ptr)(void) = (void(*)(void))0x4B4E; // put your actual function address here

    asm volatile (
        "move.l %1, %%a0\n\t"  // load function pointer into a0
        "jsr (%%a0)\n\t"       // call function via a0
        "move.b %%d7, %0\n\t"  // move result from d7 to output variable
        : "=r" (result)        // output in any register
        : "r" (func_ptr)       // input function pointer in any register
        : "a0", "d7", "memory" // clobbered registers
    );
    return result;
}