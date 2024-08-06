
#include <stdio.h>
#include <string.h>

#include "dataserver_utils.h"

/*simple hex dump, small data only*/
int d2s(char *s, int ls, uint8_t *buf, size_t size)
{
    int i = 0;
    char tmp[8];
    int ret;
    int off = 0;

    s[0] = '\0';

    /**
     * format: [19 20 21 22/. !"]
     */

    for (; i < size; i++) {
        if ((i + 1) < size)
            ret = snprintf(tmp, sizeof(tmp), "%.2x ", buf[i]);
        else
            ret = snprintf(tmp, sizeof(tmp), "%.2x", buf[i]);

        if ((off + ret + 1) <= ls) {
            memcpy(s + off, tmp, ret + 1);
            off += ret;
        }
    }

    for (i = 0; i < size; i++) {
        uint8_t c = buf[i];
        if (c < 0x20 || c >= 0x7f)
            c = '.';

        ret = snprintf(tmp, sizeof(tmp), "%c", c);

        if ((off + ret + 1) <= ls) {
            memcpy(s + off, tmp, ret + 1);
            off += ret;
        }
    }

    return 0;
}


