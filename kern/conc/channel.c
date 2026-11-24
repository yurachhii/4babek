/*
 * channel.c
 *
 *  Created on: Sep 22, 2024
 *      Author: HP
 */
#include "channel.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <inc/string.h>
#include <inc/disk.h>

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#4] BLOCKING - [0] GIVEN FUNCTIONS
//===============================
// 1) INITIALIZE THE CHANNEL:
//===============================
// initialize its lock & queue
void init_channel(struct Channel *chan, char *name)
{
	strcpy(chan->name, name);
	init_queue(&(chan->queue));
}
/************************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//
//===============================
// 2) SLEEP ON A GIVEN CHANNEL:
//===============================
// Atomically release lock and sleep on chan.
// Reacquires lock when awakened.
// Ref: xv6-x86 OS code
void sleep(struct Channel *chanUWU, struct kspinlock* lk)
{
    //TODO: [PROJECT'26.GM#4] BLOCKING - [13] Channel sleep
    struct Env *ElRunn1ng_pr0c3ss = get_cpu_proc() ;
    acquire_kspinlock(&ProcessQueues.qlock);
    enqueue(&(chanUWU->queue),ElRunn1ng_pr0c3ss);

    (*ElRunn1ng_pr0c3ss).env_status=3;
    release_kspinlock(lk);

    sched() ;
    release_kspinlock(&ProcessQueues.qlock);acquire_kspinlock(lk);


}

//==================================================
// 3) WAKEUP ONE BLOCKED PROCESS ON A GIVEN CHANNEL:
//==================================================
// Wake up ONE process sleeping on chan.
// The qlock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes
void wakeup_one(struct Channel *chanUwU)
{


        acquire_kspinlock(&ProcessQueues.qlock);

        if (queue_size(&((chanUwU)->queue)) > 0)
        {

            struct Env *one_pr0c = dequeue(&((chanUwU)->queue));
            (* one_pr0c). env_status = 1;

                sched_insert_ready(one_pr0c);

        }
        release_kspinlock(&ProcessQueues.qlock);


}


//====================================================
// 4) WAKEUP ALL BLOCKED PROCESSES ON A GIVEN CHANNEL:
//====================================================
// Wake up all processes sleeping on chan.
// The queues lock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes
void wakeup_all(struct Channel *chanUwU)
{

    acquire_kspinlock(&ProcessQueues.qlock);

    while (queue_size(&((chanUwU)->queue)) > 0)
    {

        struct Env *one_pr0c = dequeue(&((chanUwU)->queue));
        (* one_pr0c). env_status = 1;

            sched_insert_ready(one_pr0c);

    }
    release_kspinlock(&ProcessQueues.qlock);
}

