#ifndef KERNEL_BRIDGE_MODEL_H
#define KERNEL_BRIDGE_MODEL_H
#include <stdint.h>
int test_kernel_mount(const char *image,unsigned char *fram);
int test_kernel_export(void);
int test_kernel_prepare(uint32_t game,const char *title);
void test_kernel_unmount(void);
#endif
