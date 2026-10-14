// A payload that crashes on purpose, a few calls deep, for the crash watcher to catch.
#include <stdio.h>
#include <unistd.h>
static volatile int *target;
__attribute__((noinline)) static int level3(int x) { return *target + x; }
__attribute__((noinline)) static int level2(int x) { return level3(x * 2) + 1; }
__attribute__((noinline)) static int level1(int x) { return level2(x + 3) + 1; }
int main(void)
{
    sleep(3);            // time for the watcher to attach
    target = (int *)0x1234;
    return level1(7);
}
