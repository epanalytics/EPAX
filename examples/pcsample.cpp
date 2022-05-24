/**
 * @file pcsample.cpp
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
/*
 * Simple example that uses ptrace along with EPAX static analysis capabilities to
 * collect and print (possibly sampled) dynamic instruction count
 */

#include "EPAX.hpp"
#include "pctools.hpp"

#ifdef HAVE_ARMV8_NATIVE
int main(int argc, char** argv){

    const char* fname;
    char** args = NULL;

    if (argc < 2){
        error_out(argv[0], "at least one argument (a path to an executable) is required");
    } else {
        fname = argv[1];
    }

    const char* fstr = getenv("PCSAMPLE_FREQ");
    uint32_t sample_usec = 500000;
    if (fstr != NULL){
        sample_usec = (uint32_t)strtol(fstr, NULL, 0);
    }

    double sample_sec = double(sample_usec)/1000000.0;

    args = &(argv[1]);

    EPAX::BIN mybin = EPAX::BIN_create(fname);
    assert(EPAX::BIN_isExecutable(mybin) && "A binary executable is required");

    pid_t bpid = launch_tracee_app(&(argv[1]), true);

    double curtime = ptimer();
    fastmap<pid_t, fastmap<uint64_t, uint32_t>::map*>::map insn_counts;
    insn_counts[bpid] = new fastmap<uint64_t, uint32_t>::map();
    PTRACE_DEBUG_PRINTF(stdout, "Main thread is %d\n", bpid);

    struct user_pt_regs* regs = new struct user_pt_regs();
    struct iovec my_iovec;
    my_iovec.iov_base = regs;
    my_iovec.iov_len = sizeof(*regs);

    do {
        double testtime = ptimer();
        if (testtime - curtime > sample_sec){
            curtime = testtime;
            for (fastmap<pid_t, fastmap<uint64_t, uint32_t>::map*>::map::const_iterator it = insn_counts.begin(); it != insn_counts.end(); ++it){
                pid_t zepid = it->first;
                int ret = syscall(SYS_tgkill, bpid, zepid, SIGSTOP);
                PTRACE_DEBUG_PRINTF(stdout, "Triggering STOP of %d\n", zepid);
            }
        }

        int status, ret = -1;
        pid_t wpid = waitpid(-1, &status, __WALL | WNOHANG);
        if (wpid == -1){
            // waitpid error
            error_out(argv[0], "error in waitpid");
        } else if (wpid == 0){
            // no result
            PTRACE_DEBUG_PRINTF(stdout, "nothing in waitpid, sleeping\n");
            usleep(sample_usec>>2);
            continue;
        }

        if (WIFCONTINUED(status)){
            // nothing
            PTRACE_DEBUG_PRINTF(stdout, "continued\n");
        } else if (WIFEXITED(status)){
            // thread dies
            PTRACE_DEBUG_PRINTF(stdout, "thread dying %d\n", wpid);
            if (wpid == bpid){
                // master thread dies
                PTRACE_DEBUG_PRINTF(stdout, "master thread dying\n");
                break;
            }
        } else if (WIFSTOPPED(status)){
            if (HAS_EVENT_STATUS(status, VFORK) || HAS_EVENT_STATUS(status, FORK) || HAS_EVENT_STATUS(status, CLONE)){
                // new thread
                pid_t new_threadid = get_new_threadid(bpid);
                PTRACE_DEBUG_PRINTF(stdout, "new thread %d\n", new_threadid);
                insn_counts[new_threadid] = new fastmap<uint64_t, uint32_t>::map();
            } else if (HAS_EVENT_STATUS(status, VFORK_DONE)){
                // nothing
                PTRACE_DEBUG_PRINTF(stdout, "stopped + vfork_done\n");
            } else if (HAS_EVENT_STATUS(status, EXIT)){
                // nothing
                PTRACE_DEBUG_PRINTF(stdout, "stopped + exit\n");
            } else if (HAS_EVENT_STATUS(status, EXEC)){
                // nothing
                PTRACE_DEBUG_PRINTF(stdout, "stopped + exec\n");
            } else {
                // handle tracer SIGSTOP
                PTRACE_DEBUG_PRINTF(stdout, "Manual stop should land here\n");

                regs->pc = 0;
                ret = ptrace(PTRACE_GETREGSET, wpid, NT_PRSTATUS, &my_iovec);
            }
        } else {
            PTRACE_DEBUG_PRINTF(stdout, "other\n");
        }

        ptrace(PTRACE_CONT, wpid, NULL, NULL);

        if (ret != -1 && insn_counts.count(wpid) == 1){
            fastmap<uint64_t, uint32_t>::map* tmap = insn_counts[wpid];
            (*tmap)[regs->pc] += 1;
            PTRACE_DEBUG_PRINTF(stdout, "\tPC of %d is %#llx\n", wpid, regs->pc);
        }

    } while (true);

    delete regs;

    fastmap<uint64_t, uint32_t>::map* totmap = new fastmap<uint64_t, uint32_t>::map();
    uint32_t total = 0;
    for (fastmap<pid_t, fastmap<uint64_t, uint32_t>::map*>::map::const_iterator it = insn_counts.begin(); it != insn_counts.end(); ++it){
        pid_t zepid = it->first;
        fastmap<uint64_t, uint32_t>::map* onemap = it->second;
        /*
        printf("=====================================================================\n");
        printf("=====================================================================\n");
        printf("============ PID %d ==============================================\n", zepid);
        printf("=====================================================================\n");
        */
        for (fastmap<uint64_t, uint32_t>::map::const_iterator mit = onemap->begin(); mit != onemap->end(); ++mit){
            uint64_t addr = mit->first;
            uint32_t count = mit->second;

            if (totmap->count(addr) == 0){
                (*totmap)[addr] = 0;
            }
            (*totmap)[addr] += count;
            total += count;
            //printf("\t\t%#lx\t%d\n", addr, count);
        }
        delete onemap;
    }

    printf("=====================================================================\n");
    printf("=====================================================================\n");
    printf("============ TOTAL ==================================================\n");
    printf("=====================================================================\n");
    for (fastmap<uint64_t, uint32_t>::map::const_iterator mit = totmap->begin(); mit != totmap->end(); ++mit){
        uint64_t addr = mit->first;
        uint32_t count = mit->second;
        uint32_t bsz = EPAX::BIN_fileSize(mybin);

        EPAX::FUNC func = EPAX::BIN_findFuncAt(mybin, addr);
        printf("=== %s\t\t%#lx\t%5.2f %%\n", (func==NULL)?"__unknown__":EPAX::FUNC_name(func).c_str(), addr, float(count)/float(total)*100.0);
    }
    delete totmap;

    EPAX::BIN_destroy(mybin);
}

#else // HAVE_ARMV8_NATIVE

int main(int argc, char** argv){
    assert(false && "ARMv8 native support not enabled... this tool is not operational");
    return -1;
}

#endif // HAVE_ARMV8_NATIVE
