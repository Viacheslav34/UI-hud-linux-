/* sysinfo.c — CPU/GPU: загрузка и температура */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

static double read_temp_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -273.0;
    int v = 0;
    int n = fscanf(f, "%d", &v);
    fclose(f);
    return n == 1 ? v / 1000.0 : -273.0;
}

static double read_temp_file_from(const char *base) {
    char path[320];
    snprintf(path, sizeof path, "%s/temp1_input", base);
    return read_temp_file(path);
}

double cpu_load(void) {
    static long long prev_total = 0, prev_idle = 0;
    FILE *f = fopen("/proc/stat", "r");
    if (!f) return 0.0;
    char line[256];
    if (!fgets(line, sizeof line, f)) { fclose(f); return 0.0; }
    fclose(f);

    long long u, n, s, idle, iow, irq, sq, st;
    if (sscanf(line, "cpu %lld %lld %lld %lld %lld %lld %lld %lld",
               &u, &n, &s, &idle, &iow, &irq, &sq, &st) < 5) return 0.0;

    long long total = u + n + s + idle + iow + irq + sq + st;
    long long idleall = idle + iow;
    double load = 0.0;
    if (prev_total > 0) {
        long long dt = total - prev_total, di = idleall - prev_idle;
        if (dt > 0) load = 1.0 - (double)di / dt;
    }
    prev_total = total;
    prev_idle = idleall;
    if (load < 0) load = 0;
    if (load > 1) load = 1;
    return load;
}

double cpu_temp(void) {
    static const char *cpu_names[] = { "k10temp", "coretemp", "zenpower", NULL };
    for (int i = 0; i < 32; i++) {
        char base[256], path[320], name[64] = "";
        snprintf(base, sizeof base, "/sys/class/hwmon/hwmon%d", i);
        snprintf(path, sizeof path, "%s/name", base);
        FILE *f = fopen(path, "r");
        if (!f) break;
        if (fgets(name, sizeof name, f)) name[strcspn(name, "\r\n")] = 0;
        fclose(f);
        int is_cpu = 0;
        for (int k = 0; cpu_names[k]; k++)
            if (strcmp(name, cpu_names[k]) == 0) { is_cpu = 1; break; }
        if (!is_cpu) continue;
        /* приоритет: общий датчик пакета/ядра */
        for (int t = 1; t <= 16; t++) {
            char label[128] = "";
            snprintf(path, sizeof path, "%s/temp%d_label", base, t);
            f = fopen(path, "r");
            if (f) {
                if (fgets(label, sizeof label, f)) label[strcspn(label, "\r\n")] = 0;
                fclose(f);
                if (strstr(label, "Package") || strstr(label, "Tdie") ||
                    strstr(label, "Tctl")   || strstr(label, "Core")) {
                    snprintf(path, sizeof path, "%s/temp%d_input", base, t);
                    double v = read_temp_file(path);
                    if (v > -100) return v;
                }
            }
        }
        double v = read_temp_file_from(base); /* temp1_input как запасной вариант */
        if (v > -100) return v;
    }
    return -273.0;
}

void gpu_info(double *load, double *temp) {
    *load = -1.0;
    *temp = -273.0;

    /* проприетарный драйвер NVIDIA */
    FILE *f = popen("nvidia-smi --query-gpu=utilization.gpu,temperature.gpu "
                    "--format=csv,noheader,nounits 2>/dev/null", "r");
    if (f) {
        char tok1[32] = "", tok2[32] = "";
        if (fscanf(f, "%31[^,], %31s", tok1, tok2) == 2) {
            if (strcmp(tok1, "N/A") != 0)
                *load = atof(tok1);
            else
                *load = 0.0;   /* простой: считаем 0% */
            if (strcmp(tok2, "N/A") != 0)
                *temp = atof(tok2);
        }
        pclose(f);
        if (*temp > -100) return;
    }

    /* открытые драйверы (nouveau и т.п.) */
    for (int c = 0; c < 4; c++) {
        char path[320];
        snprintf(path, sizeof path, "/sys/class/drm/card%d/device/hwmon", c);
        DIR *dir = opendir(path);
        if (!dir) continue;
        struct dirent *e;
        while ((e = readdir(dir))) {
            if (strncmp(e->d_name, "hwmon", 5) != 0) continue;
            char full[512];
            snprintf(full, sizeof full, "%s/%s/temp1_input", path, e->d_name);
            double v = read_temp_file(full);
            if (v > -100 && v < 150) { *temp = v; closedir(dir); return; }
        }
        closedir(dir);
    }
}
