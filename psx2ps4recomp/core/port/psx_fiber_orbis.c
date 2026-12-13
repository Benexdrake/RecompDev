/* PS4 port of psx_fiber.h: OpenOrbis has no makecontext, so switch stacks by
 * hand (SysV x86-64: callee-saved registers, x87 control word, MXCSR). */
#include <stdint.h>
#include <stdlib.h>
#include "psx_fiber.h"

void orbis_fiber_switch_asm(void **save_sp, void *load_sp);
void orbis_fiber_trampoline(void);
__asm__(".text\n"
        ".globl orbis_fiber_switch_asm\norbis_fiber_switch_asm:\n"
        "pushq %rbp\npushq %rbx\npushq %r12\npushq %r13\npushq %r14\npushq %r15\n"
        "subq $8,%rsp\nstmxcsr (%rsp)\nfnstcw 4(%rsp)\n"
        "movq %rsp,(%rdi)\nmovq %rsi,%rsp\n"
        "ldmxcsr (%rsp)\nfldcw 4(%rsp)\naddq $8,%rsp\n"
        "popq %r15\npopq %r14\npopq %r13\npopq %r12\npopq %rbx\npopq %rbp\nret\n"
        ".globl orbis_fiber_trampoline\norbis_fiber_trampoline:\n"
        "movq %r12,%rdi\ncallq *%r13\ncallq abort\n");

typedef struct {
    void *sp;
    char *stack;
} OrbisFiber;

static OrbisFiber *s_current;   /* guest scheduler thread only */

psx_fiber_t psx_fiber_convert_thread(void)
{
    if (!s_current) s_current = calloc(1, sizeof *s_current);
    return (psx_fiber_t)s_current;
}

psx_fiber_t psx_fiber_current(void) { return (psx_fiber_t)s_current; }

psx_fiber_t psx_fiber_create(size_t stack_size, psx_fiber_entry entry, void *arg)
{
    OrbisFiber *f = calloc(1, sizeof *f);
    if (!f) return NULL;
    if (stack_size < (8u << 20)) stack_size = 8u << 20;
    f->stack = malloc(stack_size);
    if (!f->stack) { free(f); return NULL; }
    uint64_t *sp = (uint64_t *)(((uintptr_t)f->stack + stack_size) & ~(uintptr_t)15);
    *--sp = 0;
    *--sp = 0;                                   /* aligns rsp at the call */
    *--sp = (uint64_t)(uintptr_t)orbis_fiber_trampoline;
    *--sp = 0;                                   /* rbp */
    *--sp = 0;                                   /* rbx */
    *--sp = (uint64_t)(uintptr_t)arg;            /* r12 */
    *--sp = (uint64_t)(uintptr_t)entry;          /* r13 */
    *--sp = 0;                                   /* r14 */
    *--sp = 0;                                   /* r15 */
    *--sp = 0x0000037F00001F80ull;               /* fpu cw : mxcsr */
    f->sp = sp;
    return (psx_fiber_t)f;
}

void psx_fiber_switch(psx_fiber_t target)
{
    OrbisFiber *from = s_current, *to = (OrbisFiber *)target;
    if (from == to) return;
    s_current = to;
    orbis_fiber_switch_asm(&from->sp, to->sp);
}

void psx_fiber_destroy(psx_fiber_t fiber)
{
    OrbisFiber *f = (OrbisFiber *)fiber;
    if (f) { free(f->stack); free(f); }
}
