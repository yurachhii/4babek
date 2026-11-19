/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include<inc/error.h>
#include <kern/ipc/ipc.h>

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
/******************************************************************************/
//TODO: [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
//=============================
// [1] Allocate MailboxHandle:
//=============================
//Allocate MailboxHandle object from the local storage of the given env
//Return:
//	a) if found: new MailboxHandle object
//	b) else: NULL
struct MailboxHandle* allocate_mailbox_handle(struct Env* e)
{
	struct MailboxHandle* handle = LIST_FIRST(&(e->__fmbhl__));
	if (handle == NULL) return NULL;
	LIST_REMOVE(&(e->__fmbhl__), handle);
	return handle;
}
//===========================
// [2] Free MailboxHandle:
//===========================
//Free MailboxHandle object by adding it to the local storage of the given env
void free_mailbox_handle(struct Env* e, struct MailboxHandle* mailboxHandle)
{
	if (mailboxHandle == NULL) return ;
	memset(mailboxHandle, 0, sizeof(struct MailboxHandle));
	LIST_INSERT_HEAD(&(e->__fmbhl__), mailboxHandle);
}
/******************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//

/**********************/
/*Kernel IPC Functions*/
/**********************/
int ipc_create_env_mailbox(struct Env *e, uint32 mailboxSize)
{
	struct Mailbox *ma1lboss = kmalloc(sizeof(struct Mailbox));
	if(ma1lboss == NULL) return E_NO_MEM ;
	ma1lboss->msgsCnt = 0 ;
	ma1lboss->msgsMaxCnt = mailboxSize ;
	ma1lboss->ownerID = e->env_id ;
	LIST_INIT(&ma1lboss->messages);
	init_channel(&ma1lboss->blockedReceivers);
	init_chanel(&ma1lboss->blockedSenders);
	init_kspinlock(&ma1lboss->lk);
	memset(&ma1lboss->receivers,0,MB_MAX_RECEIVERS);
	memset(&ma1lboss->senders,0,MB_MAX_SENDERS);
	e->myMailBox = ma1lboss;
	return 0;
}
int ipc_delete_env_mailbox(struct Env *e)
{
	if(e->myMailBox == NULL){
		return E_MB_NOT_EXIST;
	}
	acquire_kspinlock(&e->myMailBox->lk);

		struct Message *benv;
		LIST_FOREACH(benv, &e->myMailBox->messages, Message){
			LIST_REMOVE(e->myMailBox->messages,benv);
			kfree(benv);
		}
		struct Env *invenv;
		LIST_FOREACH(invenv , &e->myMailBox->blockedSenders.queue , Env){
			struct Message *meggesIsMade = kmalloc(sizeof(struct Message));
			meggesIsMade->senderID = e->env_id ; meggesIsMade->type = MSG_SEND_INV_MB;
			meggesIsMade->receiverID = invenv->env_id ;meggesIsMade->length =0;
			acquire_kspinlock(&invenv->myMailBox->lk);
			LIST_INSERT_TAIL(&invenv->myMailBox->messages,meggesIsMade);
			invenv->myMailBox->msgsCnt++;
			release_kspinlock(&invenv->myMailBox->lk);
		}
		wakeup_all(&e->myMailBox->blockedSenders);
		e->myMailBox->msgsCnt = 0 ; e->myMailBox->ownerID = 0 ;e->myMailBox->msgsMaxCnt=0 ; e->myMailBox->name[0] ='/0' ;
		memset(e->myMailBox->receivers , 0 , sizeof(e->myMailBox->receivers));
		memset(e->myMailBox->senders , 0 , sizeof(e->myMailBox->senders));
	release_kspinlock(&e->myMailBox->lk);
	kfree(e->myMailBox); e->myMailBox = NULL;
	return 0;
}
int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [5] ipc_get_mailbox
	//Your code is here
	//Comment the following line
	panic("ipc_get_mailbox() is not implemented yet...!!");

	/* Get a pointer to the mailbox object using the info from the given handle
	 * "mb" is a return param (passed by reference)
	 */
}

/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [5] sys_ipc_send
	//Your code is here
	//Comment the following line
	panic("sys_ipc_send() is not implemented yet...!!");

}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	//Your code is here
	//Comment the following line
	panic("sys_ipc_receive() is not implemented yet...!!");

}
int sys_ipc_create_mailbox(char *mailboxName)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [1] sys_ipc_create_mailbox
	//Your code is here
	//Comment the following line
	panic("sys_ipc_create_mailbox() is not implemented yet...!!");
}

int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [2] sys_ipc_delete_mailbox
	//Your code is here
	//Comment the following line
	panic("sys_ipc_delete_mailbox() is not implemented yet...!!");
}

int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [3] sys_ipc_connect
	//Your code is here
	//Comment the following line
	panic("sys_ipc_connect() is not implemented yet...!!");
}

int sys_ipc_disconnect(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [4] sys_ipc_disconnect
	//Your code is here
	//Comment the following line
	panic("sys_ipc_disconnect() is not implemented yet...!!");
}

int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [7] sys_ipc_broadcast
	//Your code is here
	//Comment the following line
	panic("sys_ipc_broadcast() is not implemented yet...!!");
}
