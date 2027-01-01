// test_target.c - behaves as TEST_MODE says and logs each input it receives
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

int main(int argc, char *argv[])
{
    const char *mode = getenv("TEST_MODE");
    const char *log_path = getenv("TEST_LOG");
    unsigned char data[4096];
    size_t size = 0, i;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;

    if (!f)
        return 99;
    size = fread(data, 1, sizeof(data), f);
    fclose(f);

    if (log_path && (f = fopen(log_path, "a")))
    {
        for (i = 0; i < size; i++)
            fprintf(f, "%02x", data[i]);
        fprintf(f, "\n");
        fclose(f);
    }

    if (!mode)
        return 0;
    if (strcmp(mode, "crash") == 0)
        *(volatile int *)0 = 0;
    if (strcmp(mode, "exit1") == 0)
        return 1;
    if (strcmp(mode, "hang") == 0)
        Sleep(60000);
    return 0;
}
