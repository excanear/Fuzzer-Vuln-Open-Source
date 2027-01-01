// auto_target.c
// Target with no calls to the fuzzer: GCC inserts the instrumentation.
//   gcc -fsanitize-coverage=trace-pc -o auto_target.exe examples\auto_target.c build\c_instrumentation.o
#include <stdio.h>

int main(int argc, char *argv[])
{
    char buf[100] = {0};
    FILE *f;

    if (argc < 2)
        return 0;
    f = fopen(argv[1], "rb");
    if (!f)
        return 1;
    fread(buf, 1, sizeof(buf), f);
    fclose(f);

    if (buf[0] == 'A')
        if (buf[1] == 'B')
            if (buf[2] == 'C')
                *(volatile int *)0 = 0; // Intentional crash

    return 0;
}
