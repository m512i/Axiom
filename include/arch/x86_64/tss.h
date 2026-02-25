#ifndef _AXIOM_TSS_H
#define _AXIOM_TSS_H

#include <types.h>

#define IST_STACK_SIZE      8192       /* 8 KB per IST stack */

void tss_init(void);
void tss_set_rsp0(uint64_t rsp0);

void tss_flush(uint16_t selector);

#endif
