#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#if defined _FORTIFY_SOURCE
#undef _FORTIFY_SOURCE
#endif

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char const *prefix = "/tmp/satyr.core";

#if defined(__clang__)
__attribute__((optnone))  
#else
__attribute__((optimize((0))))
#endif
int
dump_core(int    depth,
          char **name)
{
    pid_t pid;
    char *pid_string;
    pid_t fork_pid;
    int status;

    if (--depth > 0)
    {
        return dump_core(depth, name);
    }

    pid = getpid();

    if (asprintf(&pid_string, "%d", pid) == -1)
    {
        return false;
    }

    fork_pid = fork();
    if (-1 == fork_pid)
    {
        free(pid_string);

        return false;
    }
    else if (0 == fork_pid)
    {
        char const *const argv[] =
        {
            "gcore",
            "-o", prefix,
            pid_string,
            NULL,
        };
        int fd;

        fd = open("/dev/null", O_WRONLY);

        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);

        close(fd);

        execv("/usr/bin/gcore", (char *const *) argv);
    }

    if (waitpid(fork_pid, &status, 0) == -1)
    {
        free(pid_string);

        return false;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        return false;
    }

    if (NULL == *name)
    {
        if (asprintf(name, "%s.%s", prefix, pid_string) == -1)
        {
            return false;
        }
    }

    free(pid_string);

    return true;
}

/* Call dump_core() from a frame which, according to its unwind information, was
 * called by itself. Unwinding such a stack never ends.
 */
#if defined(__x86_64__)
#define HAVE_LOOPING_STACK 1
__asm__(
    ".text\n"
    ".type dump_core_looping, %function\n"
    "dump_core_looping:\n"
    ".cfi_startproc\n"
    "    pushq %rbx\n"
    "    subq $16, %rsp\n"
    "    leaq 1f(%rip), %rax\n"
    "    movq %rax, (%rsp)\n"
    "    movq %rsp, %rbx\n"
    "    .cfi_def_cfa %rbx, 8\n"
    "    .cfi_offset %rip, -8\n"
    "    call dump_core\n"
    "1:\n"
    "    addq $16, %rsp\n"
    "    popq %rbx\n"
    "    ret\n"
    ".cfi_endproc\n"
    ".size dump_core_looping, . - dump_core_looping\n"
);
#elif defined(__aarch64__)
#define HAVE_LOOPING_STACK 1
__asm__(
    ".text\n"
    ".type dump_core_looping, %function\n"
    "dump_core_looping:\n"
    ".cfi_startproc\n"
    "    stp x29, x30, [sp, #-16]!\n"
    "    .cfi_def_cfa sp, 0\n"
    "    .cfi_same_value x30\n"
    "    bl dump_core\n"
    "    ldp x29, x30, [sp], #16\n"
    "    ret\n"
    ".cfi_endproc\n"
    ".size dump_core_looping, . - dump_core_looping\n"
);
#endif

#ifdef HAVE_LOOPING_STACK
int
dump_core_looping(int    depth,
                  char **name);
#endif

int
main (int    argc,
      char **argv)
{
    int depth;
    char *name = NULL;

    if (strcmp(argv[1], "loop") == 0)
    {
#ifdef HAVE_LOOPING_STACK
        if (!dump_core_looping(1, &name))
        {
            return EXIT_FAILURE;
        }
#else
        /* Not implemented for this architecture, print no path. */
        return EXIT_SUCCESS;
#endif
    }
    else
    {
        depth = atoi(argv[1]);

        if (!dump_core(depth, &name))
        {
            return EXIT_FAILURE;
        }
    }

    printf("%s", name);

    return EXIT_SUCCESS;
}
