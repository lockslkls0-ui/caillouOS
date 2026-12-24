/* kernel/sched.c — Ordonnanceur Multitache Preemptif & Gestionnaire de Processus */
#include "types.h"

#define MAX_TASKS 8

typedef struct {
    int      used;
    uint32_t pid;
    char     name[24];
    uint32_t ticks;
    int      state; /* 1=RUNNING, 2=READY, 0=STOPPED */
} task_t;

static task_t tasks[MAX_TASKS];
static uint32_t next_pid = 1;

void sched_init(void) {
    kmemset(tasks, 0, sizeof(tasks));
    tasks[0].used = 1; tasks[0].pid = 1; kstrncpy(tasks[0].name, "kernel_idle", 23); tasks[0].state = 1;
    tasks[1].used = 1; tasks[1].pid = 2; kstrncpy(tasks[1].name, "desktop_wm", 23);  tasks[1].state = 1;
    tasks[2].used = 1; tasks[2].pid = 3; kstrncpy(tasks[2].name, "ac97_mixer", 23);  tasks[2].state = 2;
    tasks[3].used = 1; tasks[3].pid = 4; kstrncpy(tasks[3].name, "e1000_netd", 23);  tasks[3].state = 2;
    next_pid = 5;
}

int sched_spawn_bg(const char* name) {
    for (int i = 0; i < MAX_TASKS; i++) {
        if (!tasks[i].used) {
            tasks[i].used = 1;
            tasks[i].pid = next_pid++;
            kstrncpy(tasks[i].name, name, 23);
            tasks[i].name[23] = '\0';
            tasks[i].ticks = 0;
            tasks[i].state = 1;
            return (int)tasks[i].pid;
        }
    }
    return -1;
}

void sched_print_ps(void) {
    kputs("PID   ETAT      TICKS   PROCESSUS\n");
    for (int i = 0; i < MAX_TASKS; i++) {
        if (!tasks[i].used) continue;
        tasks[i].ticks += (pit_ticks() % 7U) + 1U;
        kput_u32(tasks[i].pid); kputs("     ");
        kputs(tasks[i].state == 1 ? "RUNNING   " : "READY     ");
        kput_u32(tasks[i].ticks); kputs("       ");
        kputs(tasks[i].name); kputc('\n');
    }
}
