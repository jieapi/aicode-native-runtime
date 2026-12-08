#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/prctl.h>
#include <unistd.h>

#ifndef PR_GET_AUXV
#define PR_GET_AUXV 0x41555856
#endif

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s: %s (errno=%d)\n", expected, #expr, errno); \
        return 1; \
    } \
} while (0)

int main(int argc, char **argv)
{
    const char *expected = argc == 1 ? "/probe" : "/child";
    if (argc != 1) CHECK(strcmp(argv[0], "different-argv0") == 0);
    Elf64_auxv_t entries[64];
    int size = prctl(PR_GET_AUXV, NULL, 0UL, 0UL, 0UL);
    CHECK(size > 0 && (size_t)size <= sizeof(entries));
    CHECK((size_t)size % sizeof(entries[0]) == 0);
    CHECK(prctl(PR_GET_AUXV, entries, sizeof(entries), 0UL, 0UL) == size);

    const char *execfn = NULL;
    int terminated = 0;
    for (size_t i = 0; i < (size_t)size / sizeof(entries[0]); i++) {
        if (entries[i].a_type == AT_NULL) {
            terminated = 1;
            break;
        }
        if (entries[i].a_type == AT_EXECFN)
            execfn = (const char *)entries[i].a_un.a_val;
    }
    CHECK(terminated);
    CHECK(execfn != NULL && strcmp(execfn, expected) == 0);
    CHECK((unsigned long)execfn == getauxval(AT_EXECFN));

    unsigned char short_buf[4] = {0, 0, 0, 0x7f};
    CHECK(prctl(PR_GET_AUXV, short_buf, 3UL, 0UL, 0UL) == size);
    CHECK(memcmp(short_buf, entries, 3) == 0 && short_buf[3] == 0x7f);
    CHECK(prctl(PR_GET_AUXV, NULL, 1UL, 0UL, 0UL) == -1 && errno == EFAULT);
    CHECK(prctl(PR_GET_AUXV, NULL, 0UL, 1UL, 0UL) == -1 && errno == EINVAL);
    CHECK(prctl(PR_GET_AUXV, NULL, 0UL, 0UL, 1UL) == -1 && errno == EINVAL);
    printf("PR_GET_AUXV: %s OK\n", expected);
    if (argc == 1) {
        fflush(stdout);
        char *child_argv[] = {"different-argv0", "child", NULL};
        execv("/child", child_argv);
        perror("execv /child");
        return 1;
    }
    return 0;
}
