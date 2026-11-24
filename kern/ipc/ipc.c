/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include<inc/error.h>
#include <kern/ipc/ipc.h>
#include <kern/mem/kheap.h>
#include <kern/proc/user_environment.h>
#include <kern/conc/kspinlock.h>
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
	LIST_INIT(&(ma1lboss->messages));
	init_channel(&ma1lboss->blockedReceivers , "Receiver Queue");
	init_channel(&ma1lboss->blockedSenders,"Sender Queue");
	init_kspinlock(&ma1lboss->lk , "MB Lock");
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
		LIST_FOREACH(benv, &(e->myMailBox->messages), Message){
			LIST_REMOVE(&(e->myMailBox->messages),benv);
			kfree(benv);
		}
		struct Env *invenv;
		LIST_FOREACH(invenv , &(e->myMailBox->blockedSenders.queue) , Env){
			struct Message *meggesIsMade = kmalloc(sizeof(struct Message));
			meggesIsMade->senderID = e->env_id ; meggesIsMade->type = MSG_SEND_INV_MB;
			meggesIsMade->receiverID = invenv->env_id ;meggesIsMade->length =0;
			acquire_kspinlock(&invenv->myMailBox->lk);
			LIST_INSERT_TAIL(&invenv->myMailBox->messages,meggesIsMade);
			invenv->myMailBox->msgsCnt++;
			release_kspinlock(&invenv->myMailBox->lk);
		}
		wakeup_all(&e->myMailBox->blockedSenders);
		e->myMailBox->msgsCnt = 0 ; e->myMailBox->ownerID = 0 ;e->myMailBox->msgsMaxCnt=0 ; e->myMailBox->name[0] ='\0' ;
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
	struct Mailbox *receiverMailBox;
	if(destMailboxHandle==0){
		struct Env *receiverAEnv;
		int checking =  envid2env(msg->receiverID , &receiverAEnv , 0);
		if(checking<0 || receiverAEnv->myMailBox ==NULL){
			return E_MB_NOT_EXIST;
		}
		receiverMailBox =  receiverAEnv->myMailBox;
	}
	else{
		int result = ipc_get_mailbox(destMailboxHandle ,&receiverMailBox,2);
		if(result!=0){return E_MB_NOT_EXIST;}
		bool Found=0;
		for(int i =0 ; i < MB_MAX_SENDERS ; i++){
			if(msg->senderID == receiverMailBox->senders[i]){
				Found = 1 ;
				break;
			}
		}
		if(!Found){return E_MB_INV_REQUEST;}
	}
	acquire_kspinlock(&receiverMailBox->lk);
	while(receiverMailBox->msgsCnt >= MSG_MAX_SIZE){
		sleep(&receiverMailBox->blockedSenders , &receiverMailBox->lk);}
	struct Message *Resala = kmalloc(sizeof(struct Message));
	if(Resala==NULL){
		release_kspinlock(&receiverMailBox->lk);
		return E_NO_MEM;}
	Resala->type = msg->type;
	Resala->length = msg->length;
	Resala->senderID = msg->senderID;
	Resala->receiverID = msg->receiverID;

	if(msg->type !=  MSG_NULL)
  for(int i = 0; i < msg->length; i++) Resala->data[i] = msg->data[i];

	LIST_INSERT_TAIL(&(receiverMailBox->messages) , Resala);

	receiverMailBox->msgsCnt++;
	wakeup_one(&receiverMailBox->blockedReceivers);
	release_kspinlock(&receiverMailBox->lk);
	return 0;
}


int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{

	struct Mailbox *receiverMailBox;
	if(srcMailboxHandle==0){
			struct Env *receiverEnviroment ;
			int checking = envid2env(msg->receiverID , &receiverEnviroment , 0);
			if(checking<0 || receiverEnviroment->myMailBox ==NULL){return E_MB_NOT_EXIST;}
			receiverMailBox =  receiverEnviroment->myMailBox;
		}
	else{
		int checking = ipc_get_mailbox(srcMailboxHandle ,&receiverMailBox,3);
		if(checking < 0 ||receiverMailBox == NULL){return E_MB_NOT_EXIST;}
		bool Found=0;
		for(int i =0 ; i<MB_MAX_RECEIVERS ; i++){
			if(msg->receiverID == receiverMailBox->receivers[i]){
				Found = 1 ;
				break;
			}
		}
		if(!Found){return E_MB_INV_REQUEST;}
	}
	acquire_kspinlock(&receiverMailBox->lk);
	while(receiverMailBox->msgsCnt==0){

		sleep(&receiverMailBox->blockedReceivers , &receiverMailBox->lk);

	}

	struct Message *Resala = LIST_FIRST(&(receiverMailBox->messages));
	LIST_REMOVE(&(receiverMailBox->messages), Resala);
	receiverMailBox->msgsCnt--;
		wakeup_one(&receiverMailBox->blockedSenders);
		if(receiverMailBox->msgsCnt==0){wakeup_all(&receiverMailBox->blockedSenders);}

	release_kspinlock(&receiverMailBox->lk);

	msg->type = Resala->type;
	msg->length = Resala->length;
	msg->receiverID = Resala->receiverID ;
	msg->senderID = Resala->senderID;
	if(Resala->type!=MSG_NULL){
		for(int i=0 ; i<Resala->length ; i++){msg->data[i] = Resala->data[i];}
	}
	kfree(Resala);
return 0;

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
