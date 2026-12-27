// Feed measured discharge samples (stdin: mV mA deciC) into src/bms.c, one line per 100 ms.
#include "bms.h"
#include <stdio.h>
int main(void) {
    static Bms b;
    Sample s = {0};
    int mv, ma, t;
    uint32_t now = 0;
    while (scanf("%d %d %d", &mv, &ma, &t) == 3) {
        for (int i = 0; i < 4; i++)
            s.mv[i] = mv;
        s.stack = 4 * mv;
        s.ma = ma;
        s.dc[0] = s.dc[1] = t;
        s.dc[2] = 250;
        step(&b, &s, now += 100, false, false);
        if (b.faults)
            break;
        printf("%d\n", soc_permille(&b));
    }
    return 0;
}
