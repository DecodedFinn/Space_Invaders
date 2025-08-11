#ifndef SCREEN_H
#define SCREEN_H

#include <stdint.h>

void        print(const char* str);
void        clear_screen(void);
void        InitIO(short device_code, short value);
char        ReadSerialUserInput(void);
uint32_t    ReadButtons(void);

#endif // PRINT_H
