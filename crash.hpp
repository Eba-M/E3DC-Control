//
//  crash.h
//  E3DC-C1
//
//  Created by Eberhard Mayer on 26.12.26.
//
#pragma once
#define _GNU_SOURCE
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <ucontext.h>
#include <stdlib.h>

// Pro Thread eigener Crash-Stack. __thread = jeder Thread hat seine Kopie.
static __thread char crash_alt_stack[128 * 1024];

static inline void crash_w(const char *s) {
    write(STDERR_FILENO, s, strlen(s));
}
static inline void crash_w_hex(uintptr_t v) {
    char buf[18];
    const char *d = "0123456789abcdef";
    buf[0]='0'; buf[1]='x';
    for (int i=0;i<16;i++) buf[2+i]=d[(v >> (60-i*4)) & 0xf];
    write(STDERR_FILENO, buf, 18);
}
static inline void crash_w_dec(long v) {
    char buf[32]; int i=(int)sizeof(buf);
    if (v==0){ write(STDERR_FILENO,"0",1); return; }
    int neg=v<0; if(neg)v=-v;
    while(v>0){ buf[--i]='0'+(v%10); v/=10; }
    if(neg) buf[--i]='-';
    write(STDERR_FILENO, buf+i, sizeof(buf)-i);
}

static void crash_handler(int sig, siginfo_t *info, void *ucontext) {
    void *frames[64];
    ucontext_t *uc = ucontext;

    crash_w("\n--- Crash ---\nSignal: "); crash_w_dec(sig);
    crash_w("\nFault-Adresse: "); crash_w_hex((uintptr_t)info->si_addr);
    crash_w("\nsi_code: "); crash_w_dec(info->si_code);
    if (sig == SIGSEGV && info->si_code == SEGV_MAPERR)
        crash_w(" (SEGV_MAPERR, nicht gemappt)");
    else if (sig == SIGSEGV && info->si_code == SEGV_ACCERR)
        crash_w(" (SEGV_ACCERR, keine Rechte / Guard Page)");

#if defined(__x86_64__)
    crash_w("\nRIP: "); crash_w_hex((uintptr_t)uc->uc_mcontext.gregs[REG_RIP]);
    crash_w("\nRSP: "); crash_w_hex((uintptr_t)uc->uc_mcontext.gregs[REG_RSP]);
#elif defined(__aarch64__)
    crash_w("\nPC: ");  crash_w_hex((uintptr_t)uc->uc_mcontext->pc);
    crash_w("\nSP: ");  crash_w_hex((uintptr_t)uc->uc_mcontext.sp);
#endif

    crash_w("\nBacktrace:\n");
    int n = backtrace(frames, 64);
    backtrace_symbols_fd(frames, n, STDERR_FILENO);
    crash_w("--- Ende ---\n");

    signal(sig, SIG_DFL);
    raise(sig);
    _exit(128 + sig);
}

// In JEDEM Thread einmal aufrufen (Main-Thread inklusive)
static inline void crash_init_thread(void) {
    stack_t ss = {0};
    ss.ss_sp    = crash_alt_stack;
    ss.ss_size  = sizeof(crash_alt_stack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
}

// Nur einmal im Main-Thread aufrufen
static inline void crash_init(void) {
    crash_init_thread();

    struct sigaction sa = {0};
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS,  &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGFPE,  &sa, NULL);
    sigaction(SIGILL,  &sa, NULL);
}
