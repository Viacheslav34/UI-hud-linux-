/* weather.c — погода через wttr.in, только ASCII */
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CACHE_SEC 600

static char buf[256];
static int have = 0;
static time_t fetched = 0;

const char *weather_get(const char *city) {
    time_t now = time(NULL);
    if (have && now - fetched < CACHE_SEC) return buf;

    char cmd[512];
    snprintf(cmd, sizeof cmd,
             "curl -s --max-time 8 \"https://wttr.in/%s?format=%%C+%%t\" 2>/dev/null",
             city);
    FILE *f = popen(cmd, "r");
    if (f) {
        char line[256] = "";
        if (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            /* оставляем только ASCII: выкидываем ° и прочую юникодную ерунду */
            char *o = buf;
            for (unsigned char *p = (unsigned char *)line; *p; p++)
                if (*p < 128 && o - buf < (int)sizeof buf - 1)
                    *o++ = (char)*p;
            *o = 0;
            if (buf[0] && !strstr(buf, "Unknown")) {
                have = 1;
                fetched = now;
            }
        }
        pclose(f);
    }
    return have ? buf : "weather: no data";
}

