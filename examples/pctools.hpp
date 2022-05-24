/**
 * @file pctools.hpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2013, EP Analytics, Inc.
 * All rights reserved.
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <elf.h>
#include <linux/uio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>
#include <assert.h>
#include <sys/time.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <sys/syscall.h>

#include <iostream>
#include <fstream>

#ifdef HAVE_CXX11
#include <unordered_map>
template<typename K, typename V> struct fastmap { typedef std::unordered_map<K, V> map; };
#else
#include <map>
template<typename K, typename V> struct fastmap { typedef std::map<K, V> map; };
#endif


#define HAS_EVENT_STATUS(__status, __name) (__status>>8 == (SIGTRAP | (PTRACE_EVENT_ ## __name <<8)))

#ifdef DEBUG_PTRACE
#define PTRACE_DEBUG_PRINTF(...) fprintf(__VA_ARGS__)
#else
#define PTRACE_DEBUG_PRINTF(...)
#endif

pid_t get_new_threadid(pid_t ppid){
    unsigned long data;
    ptrace(PTRACE_GETEVENTMSG, ppid, 0, &data);
    return pid_t(data);
}

void error_out(char* prg, const char* msg){
    std::cerr << "error: " << msg << std::endl << std::endl;
    std::cerr << "usage: " << prg << " <path_to_executable> [<arg1> [<arg2>] ...]" << std::endl;
    exit(1);
}

pid_t launch_tracee_app(char** args, bool start_app){
    pid_t bpid = fork();
    if (bpid == 0){
        // child/tracee
        ptrace(PTRACE_TRACEME, 0, NULL, NULL);
        int ret = execvp(args[0], args);
        error_out(args[0], "execvp failed");
        assert(false && "should not arrive");
    }

    // parent/tracer
    wait(NULL);
    ptrace(PTRACE_SETOPTIONS, bpid, 0, PTRACE_O_TRACEVFORK | PTRACE_O_TRACEFORK | PTRACE_O_TRACECLONE | PTRACE_O_TRACEEXIT | PTRACE_O_TRACEVFORKDONE | PTRACE_O_TRACEEXEC);

    if (start_app){
        ptrace(PTRACE_CONT, bpid, 0, 0);
    }

    return bpid;
}

double ptimer() {
    struct timeval timestr;
    gettimeofday(&timestr, NULL);
    return (double)timestr.tv_sec + 1.0E-06*(double)timestr.tv_usec;
}

