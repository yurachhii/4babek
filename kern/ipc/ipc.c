/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include <kern/cpu/cpu.h>
#include <inc/error.h>
#include <kern/ipc/ipc.h>
#include <kern/mem/kheap.h>
#include <kern/proc/user_environment.h>
#include <kern/conc/kspinlock.h>
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
/******************************************************************************/
// TODO: [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
//=============================
//  [1] Allocate MailboxHandle:
//=============================
// Allocate MailboxHandle object from the local storage of the given env
// Return:
//	a) if found: new MailboxHandle object
//	b) else: NULL
struct MailboxHandle *allocate_mailbox_handle(struct Env *e)
{
	struct MailboxHandle *handle = LIST_FIRST(&(e->__fmbhl__));
	if (handle == NULL)
		return NULL;
	LIST_REMOVE(&(e->__fmbhl__), handle);
	return handle;
}
//===========================
// [2] Free MailboxHandle:
//===========================
// Free MailboxHandle object by adding it to the local storage of the given env
void free_mailbox_handle(struct Env *e, struct MailboxHandle *mailboxHandle)
{
	if (mailboxHandle == NULL)
		return;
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
	if (ma1lboss == NULL)
		return E_NO_MEM;
	ma1lboss->msgsCnt = 0;
	ma1lboss->msgsMaxCnt = mailboxSize;
	ma1lboss->ownerID = e->env_id;
	LIST_INIT(&(ma1lboss->messages));
	init_channel(&ma1lboss->blockedReceivers, "Receiver Queue");
	init_channel(&ma1lboss->blockedSenders, "Sender Queue");
	init_kspinlock(&ma1lboss->lk, "MB Lock");
	memset(&ma1lboss->receivers, 0, MB_MAX_RECEIVERS);
	memset(&ma1lboss->senders, 0, MB_MAX_SENDERS);
	e->myMailBox = ma1lboss;
	return 0;
}

int ipc_delete_env_mailbox(struct Env *e)
{
	if (e->myMailBox == NULL)
	{return E_MB_NOT_EXIST;}
	acquire_kspinlock(&e->myMailBox->lk);

	struct Message *benv;
	LIST_FOREACH(benv, &(e->myMailBox->messages), Message)
	{LIST_REMOVE(&(e->myMailBox->messages), benv);
		kfree(benv);}
	struct Env *invenv;
	LIST_FOREACH(invenv, &(e->myMailBox->blockedSenders.queue), Env)
	{
		struct Message *meggesIsMade = kmalloc(sizeof(struct Message));
		meggesIsMade->senderID = e->env_id;
		meggesIsMade->type = MSG_SEND_INV_MB;
		meggesIsMade->receiverID = invenv->env_id;
		meggesIsMade->length = 0;
		acquire_kspinlock(&invenv->myMailBox->lk);
		LIST_INSERT_TAIL(&invenv->myMailBox->messages, meggesIsMade);
		invenv->myMailBox->msgsCnt++;
		release_kspinlock(&invenv->myMailBox->lk);
	}
	wakeup_all(&e->myMailBox->blockedSenders);
	e->myMailBox->msgsCnt = 0;e->myMailBox->ownerID = 0;e->myMailBox->msgsMaxCnt = 0;
	e->myMailBox->name[0] = '\0';
memset(e->myMailBox->receivers, 0, sizeof(e->myMailBox->receivers));
	memset(e->myMailBox->senders, 0, sizeof(e->myMailBox->senders));
release_kspinlock(&e->myMailBox->lk);
	kfree(e->myMailBox);e->myMailBox = NULL;
	return 0;
}

int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb, uint8 connectType)
{
	struct Env *curr_env = get_cpu_proc();
	uint32 receiver_mb_handle = mailboxHandle | 0x80000000;

	acquire_kspinlock(&(curr_env->mailboxHandles.handleslock));

	struct MailboxHandle *curr_mb_handle = NULL;
	struct MailboxHandle *handel_iter;
	LIST_FOREACH(handel_iter, &(curr_env->mailboxHandles.mailbox_handles_list), MailboxHandle)
	{
		if ((uint32)handel_iter == receiver_mb_handle)
		{
			curr_mb_handle = handel_iter;
			break;
		}
	}
	if (curr_mb_handle == NULL)
	{
		release_kspinlock(&(curr_env->mailboxHandles.handleslock));
		return E_MB_NOT_EXIST;
	}

	struct Mailbox *curr_mb = (struct Mailbox *)curr_mb_handle->mailboxVA;
	uint8 conec_type = (connectType != 0) ? connectType : curr_mb_handle->connectionType;

	release_kspinlock(&(curr_env->mailboxHandles.handleslock));

	// Step 3
	acquire_kspinlock(&(curr_mb->lk));
	bool isOwner = (curr_mb->ownerID == curr_env->env_id);

	if (conec_type == MB_OWNER)
	{
		if (!isOwner)
		{
			release_kspinlock(&(curr_mb->lk));
			return E_MB_INV_OWNER;
		}
	}
	else if (conec_type == MB_SENDER)
	{
		bool found = isOwner; // owner is always allowed
		for (int i = 0; i < MB_MAX_SENDERS && !found; i++)
			if (curr_mb->senders[i] == curr_env->env_id)
				found = 1;
		if (!found)
		{
			release_kspinlock(&(curr_mb->lk));
			return E_MB_INV_REQUEST;
		}
	}
	else if (conec_type == MB_RECEIVER)
	{
		bool found = isOwner; // owner is always allowed
		for (int i = 0; i < MB_MAX_RECEIVERS && !found; i++)
			if (curr_mb->receivers[i] == curr_env->env_id)
				found = 1;
		if (!found)
		{
			release_kspinlock(&(curr_mb->lk));
			return E_MB_INV_REQUEST;
		}
	}

	release_kspinlock(&(curr_mb->lk));

	*mb = curr_mb;
	return 0;
}
/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	struct Mailbox *receiverMailBox;
	if (destMailboxHandle == 0)
	{
		struct Env *receiverAEnv;
		int checking = envid2env(msg->receiverID, &receiverAEnv, 0);
		if (checking < 0 || receiverAEnv->myMailBox == NULL)
		{
			return E_MB_NOT_EXIST;
		}
		receiverMailBox = receiverAEnv->myMailBox;
	}
	else
	{
		ipc_get_mailbox(destMailboxHandle, &receiverMailBox, 2);
		if(receiverMailBox==NULL) return E_MB_NOT_EXIST;
//		bool Found = 0;
//		for (int i = 0; i < MB_MAX_SENDERS; i++)
//		{
//			if (msg->senderID == receiverMailBox->senders[i])
//			{
//				Found = 1;
//				break;
//			}
//		}
//		if (!Found)
//		{
//			return E_MB_INV_REQUEST;
//		}
	}
	acquire_kspinlock(&receiverMailBox->lk);
	while (receiverMailBox->msgsCnt >= MSG_MAX_SIZE)
	{
		sleep(&receiverMailBox->blockedSenders, &receiverMailBox->lk);
	}
	struct Message *Resala = kmalloc(sizeof(struct Message));
	if (Resala == NULL)
	{
		release_kspinlock(&receiverMailBox->lk);
		return E_NO_MEM;
	}
	Resala->type = msg->type;
	Resala->length = msg->length;
	Resala->senderID = msg->senderID;
	Resala->receiverID = msg->receiverID;

	if (msg->type != MSG_NULL)
		for (int i = 0; i < msg->length; i++)
			Resala->data[i] = msg->data[i];

	LIST_INSERT_TAIL(&(receiverMailBox->messages), Resala);

	receiverMailBox->msgsCnt++;
	wakeup_one(&receiverMailBox->blockedReceivers);
	release_kspinlock(&receiverMailBox->lk);
	return 0;
}

int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{

	struct Mailbox *receiverMailBox;
	if (srcMailboxHandle == 0)
	{
		struct Env *receiverEnviroment=get_cpu_proc();

		if (receiverEnviroment->myMailBox == NULL)
		{
			return E_MB_NOT_EXIST;
		}
		receiverMailBox = receiverEnviroment->myMailBox;
	}
	else
	{
		ipc_get_mailbox(srcMailboxHandle, &receiverMailBox, 3);
		if (receiverMailBox == NULL)
		{
			return E_MB_NOT_EXIST;
		}
//		bool Found = 0;
//		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
//		{
//			if (msg->receiverID == receiverMailBox->receivers[i])
//			{
//				Found = 1;
//				break;
//			}
//		}
//		if (!Found)
//		{
//			return E_MB_INV_REQUEST;
//		}
	}
	acquire_kspinlock(&receiverMailBox->lk);
	while (receiverMailBox->msgsCnt == 0)
	{

		sleep(&receiverMailBox->blockedReceivers, &receiverMailBox->lk);
	}

	struct Message *Resala = LIST_FIRST(&(receiverMailBox->messages));
	LIST_REMOVE(&(receiverMailBox->messages), Resala);
	receiverMailBox->msgsCnt--;
	wakeup_one(&receiverMailBox->blockedSenders);
	if (receiverMailBox->msgsCnt == 0)
	{
		wakeup_all(&receiverMailBox->blockedSenders);
	}

	release_kspinlock(&receiverMailBox->lk);

	msg->type = Resala->type;
	msg->length = Resala->length;
	msg->receiverID = Resala->receiverID;
	msg->senderID = Resala->senderID;
	if (Resala->type != MSG_NULL)
	{
		for (int i = 0; i < Resala->length; i++)
		{
			msg->data[i] = Resala->data[i];
		}
	}
	kfree(Resala);
	return 0;
}
int sys_ipc_create_mailbox(char *mailboxName)
{
	struct Env *el3amaleya_el7aleya = get_cpu_proc();

	if (LIST_SIZE(&mailbox_list) >= MB_MAX_LIST_SIZE)
	{
		return E_MB_LIST_FULL;
	}

	struct Mailbox *sando2_iter;
	LIST_FOREACH(sando2_iter, &mailbox_list, Mailbox)
	{
		if (sando2_iter->ownerID == el3amaleya_el7aleya->env_id && strcmp(sando2_iter->name, mailboxName) == 0)
		{
			return E_MB_EXIST;
		}
	}

	acquire_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	if (LIST_SIZE(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list)) >= MB_MAX_HANDLES)
	{
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		return E_MB_HANDLES_FULL;
	}

	struct Mailbox *elsandoo2_elgedeed = kmalloc(sizeof(struct Mailbox));
	if (elsandoo2_elgedeed == NULL)
	{
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		return E_NO_MEM;
	}

	struct MailboxHandle *el2okra = allocate_mailbox_handle(el3amaleya_el7aleya);
	if (el2okra == NULL)
	{
		kfree(elsandoo2_elgedeed);
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		return E_MB_HANDLES_FULL;
	}

	elsandoo2_elgedeed->ownerID = el3amaleya_el7aleya->env_id;
	strcpy(elsandoo2_elgedeed->name, mailboxName);
	LIST_INIT(&(elsandoo2_elgedeed->messages));
	elsandoo2_elgedeed->msgsCnt = 0;
	elsandoo2_elgedeed->msgsMaxCnt = MB_MAX_MESSAGES;
	for (int i = 0; i < MB_MAX_SENDERS; i++)
	{
		elsandoo2_elgedeed->senders[i] = 0;
	}
	for (int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		elsandoo2_elgedeed->receivers[i] = 0;
	}
	init_kspinlock(&(elsandoo2_elgedeed->lk), "mailbox_lk");

	el2okra->mailboxVA = (uint32)elsandoo2_elgedeed;
	el2okra->connectionType = MB_OWNER;

	LIST_INSERT_TAIL(&mailbox_list, elsandoo2_elgedeed);
	LIST_INSERT_TAIL(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), el2okra);

	release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));

	return (int)((uint32)el2okra & 0x7FFFFFFF);
}

int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	struct Env *el3amaleya_el7aleya = get_cpu_proc();

	struct Mailbox *elsando2 = NULL;
	int ret = ipc_get_mailbox(mailboxHandle, &elsando2, MB_OWNER);
	if (ret < 0)
	{
		return ret;
	}

	acquire_kspinlock(&(elsando2->lk));

	if (elsando2->ownerID != el3amaleya_el7aleya->env_id)
	{
		release_kspinlock(&(elsando2->lk));
		return E_MB_INV_OWNER;
	}

	struct Message *m_iter;
	LIST_FOREACH(m_iter, &(elsando2->messages), Message)
	{
		LIST_REMOVE(&(elsando2->messages), m_iter);
		kfree(m_iter);
	}
	elsando2->msgsCnt = 0;

	for (int i = 0; i < MB_MAX_SENDERS; i++)
	{
		if (elsando2->senders[i] != 0)
		{
			struct Env *peer = NULL;
			if (envid2env(elsando2->senders[i], &peer, 0) == 0)
			{
				acquire_kspinlock(&(peer->mailboxHandles.handleslock));
				struct MailboxHandle *h_iter;
				LIST_FOREACH(h_iter, &(peer->mailboxHandles.mailbox_handles_list), MailboxHandle)
				{
					if (h_iter->mailboxVA == (uint32)elsando2 && h_iter->connectionType == MB_SENDER)
					{
						LIST_REMOVE(&(peer->mailboxHandles.mailbox_handles_list), h_iter);
						free_mailbox_handle(peer, h_iter);
						break;
					}
				}
				release_kspinlock(&(peer->mailboxHandles.handleslock));
			}
			elsando2->senders[i] = 0;
		}
	}

	for (int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		if (elsando2->receivers[i] != 0)
		{
			struct Env *peer = NULL;
			if (envid2env(elsando2->receivers[i], &peer, 0) == 0)
			{
				acquire_kspinlock(&(peer->mailboxHandles.handleslock));
				struct MailboxHandle *h_iter;
				LIST_FOREACH(h_iter, &(peer->mailboxHandles.mailbox_handles_list), MailboxHandle)
				{
					if (h_iter->mailboxVA == (uint32)elsando2 && h_iter->connectionType == MB_RECEIVER)
					{
						LIST_REMOVE(&(peer->mailboxHandles.mailbox_handles_list), h_iter);
						free_mailbox_handle(peer, h_iter);
						break;
					}
				}
				release_kspinlock(&(peer->mailboxHandles.handleslock));
			}
			elsando2->receivers[i] = 0;
		}
	}

	acquire_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	struct MailboxHandle *owner_h;
	LIST_FOREACH(owner_h, &(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), MailboxHandle)
	{
		if (owner_h->mailboxVA == (uint32)elsando2 && owner_h->connectionType == MB_OWNER)
		{
			LIST_REMOVE(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), owner_h);
			free_mailbox_handle(el3amaleya_el7aleya, owner_h);
			break;
		}
	}
	release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));

	LIST_REMOVE(&mailbox_list, elsando2);
	elsando2->ownerID = 0;
	elsando2->name[0] = '\0';

	release_kspinlock(&(elsando2->lk));

	kfree(elsando2);
	return 0;
}

int sys_ipc_connect(uint32 elmalek_ID, char *esm_elsando2, uint8 connectType)
{
	struct Env *el3amaleya_el7aleya = get_cpu_proc();

	struct Mailbox *matching_sando2 = NULL;
	struct Mailbox *sando2_iter;
	LIST_FOREACH(sando2_iter, &mailbox_list, Mailbox)
	{
		if (sando2_iter->ownerID == elmalek_ID && strcmp(sando2_iter->name, esm_elsando2) == 0)
		{
			matching_sando2 = sando2_iter;break;
		}
	}
	if (matching_sando2 == NULL)
	{
		return E_MB_NOT_EXIST;
	}

	acquire_kspinlock(&(matching_sando2->lk));

	if (matching_sando2->ownerID == el3amaleya_el7aleya->env_id)
	{
		release_kspinlock(&(matching_sando2->lk));return E_MB_INV_REQUEST;
	}

	if (connectType != MB_SENDER && connectType != MB_RECEIVER)
	{
		release_kspinlock(&(matching_sando2->lk));return E_MB_INV_REQUEST;
	}

	for (int i = 0; i < MB_MAX_SENDERS; i++)
	{
		if (matching_sando2->senders[i] == el3amaleya_el7aleya->env_id)
		{
			release_kspinlock(&(matching_sando2->lk));return E_MB_ENV_CONNECTED;
		}
	}
	for (int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		if (matching_sando2->receivers[i] == el3amaleya_el7aleya->env_id)
		{release_kspinlock(&(matching_sando2->lk));	return E_MB_ENV_CONNECTED;}
	}

	acquire_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	if (LIST_SIZE(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list)) >= MB_MAX_HANDLES)
	{
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		release_kspinlock(&(matching_sando2->lk));
		return E_MB_HANDLES_FULL;
	}

	struct MailboxHandle *el2okra = allocate_mailbox_handle(el3amaleya_el7aleya);
	if (el2okra == NULL)
	{
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		release_kspinlock(&(matching_sando2->lk));return E_MB_HANDLES_FULL;
	}

	bool added = 0;
	if (connectType == MB_SENDER)
	{
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (matching_sando2->senders[i] == 0)
			{matching_sando2->senders[i] = el3amaleya_el7aleya->env_id;
				added = 1;break;}
		}
	}
	else if (connectType == MB_RECEIVER)
	{
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (matching_sando2->receivers[i] == 0)
			{
				matching_sando2->receivers[i] = el3amaleya_el7aleya->env_id;
				added = 1;
				break;
			}
		}
	}

	if (!added)
	{
		free_mailbox_handle(el3amaleya_el7aleya, el2okra);
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		release_kspinlock(&(matching_sando2->lk));
		return E_MB_INV_REQUEST;
	}

	el2okra->mailboxVA = (uint32)matching_sando2;
	el2okra->connectionType = connectType;
	LIST_INSERT_TAIL(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), el2okra);

	release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	release_kspinlock(&(matching_sando2->lk));

	return (int)((uint32)el2okra & 0x7FFFFFFF);
}

int sys_ipc_disconnect(uint32 mailboxHandle)
{
	struct Env *el3amaleya_el7aleya = get_cpu_proc();
	uint32 ell3enwan_elmostahdaf = mailboxHandle | 0x80000000;

	acquire_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	struct MailboxHandle *el2okra = NULL;
	struct MailboxHandle *el2okra_iter;
	LIST_FOREACH(el2okra_iter, &(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), MailboxHandle)
	{
		if ((uint32)el2okra_iter == ell3enwan_elmostahdaf)
		{
			el2okra = el2okra_iter;
			break;
		}
	}
	if (el2okra == NULL)
	{
		release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
		return E_MB_NOT_EXIST;
	}

	struct Mailbox *matching_sando2 = (struct Mailbox *)el2okra->mailboxVA;
	uint8 ctype = el2okra->connectionType;
	release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));

	int ret = ipc_get_mailbox(mailboxHandle, &matching_sando2, ctype);
	if (ret < 0)
	{
		return ret;
	}

	acquire_kspinlock(&(matching_sando2->lk));
	if (matching_sando2->ownerID == el3amaleya_el7aleya->env_id || ctype == MB_OWNER)
	{
		release_kspinlock(&(matching_sando2->lk));
		return E_MB_INV_REQUEST;
	}

	bool found = 0;
	if (ctype == MB_SENDER)
	{
		for (int i = 0; i < MB_MAX_SENDERS; i++)
		{
			if (matching_sando2->senders[i] == el3amaleya_el7aleya->env_id)
			{
				matching_sando2->senders[i] = 0;
				found = 1;
				break;
			}
		}
	}
	else if (ctype == MB_RECEIVER)
	{
		for (int i = 0; i < MB_MAX_RECEIVERS; i++)
		{
			if (matching_sando2->receivers[i] == el3amaleya_el7aleya->env_id)
			{
				matching_sando2->receivers[i] = 0;
				found = 1;
				break;
			}
		}
	}

	if (!found)
	{
		release_kspinlock(&(matching_sando2->lk));
		return E_MB_INV_REQUEST;
	}

	acquire_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));
	LIST_REMOVE(&(el3amaleya_el7aleya->mailboxHandles.mailbox_handles_list), el2okra);
	free_mailbox_handle(el3amaleya_el7aleya, el2okra);
	release_kspinlock(&(el3amaleya_el7aleya->mailboxHandles.handleslock));

	release_kspinlock(&(matching_sando2->lk));
	return 0;
}

int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *resala)
{
	struct Env *curr_env = get_cpu_proc();
	struct Mailbox *mb = NULL;

	// cprintf_colored(TEXT_cyan, "================================");
	// cprintf_colored(TEXT_cyan, "debug: start search for sender\n");
	int ret = ipc_get_mailbox(destMailboxHandle, &mb, MB_SENDER);
	// cprintf_colored(TEXT_cyan, "================================");
	// cprintf_colored(TEXT_cyan, "debug: after ipc_get_mailbox\n");
	if (ret < 0)
	{
		return ret;
	}
	// cprintf_colored(TEXT_cyan, "================================");
	// cprintf_colored(TEXT_cyan, "debug: search done\n");

	int failed_cnt = 0;

	acquire_kspinlock(&(mb->lk));
	for (int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		uint32 reciverID = mb->receivers[i];
		if (reciverID == 0)
		{
			continue;
		}

		struct Env *receiverEnv = NULL;
		if (envid2env(reciverID, &receiverEnv, 0) < 0)
		{
			failed_cnt++;
			continue;
		}

		struct Mailbox *local_sando2 = receiverEnv->myMailBox;
		acquire_kspinlock(&(local_sando2->lk));

		if (local_sando2->msgsCnt >= local_sando2->msgsMaxCnt)
		{
			release_kspinlock(&(local_sando2->lk));
			failed_cnt++;
			continue;
		}

		struct Message *new_resala = kmalloc(sizeof(struct Message));
		if (new_resala == NULL)
		{
			release_kspinlock(&(local_sando2->lk));
			failed_cnt++;
			continue;
		}

		*new_resala = *resala;
		new_resala->senderID = curr_env->env_id;
		new_resala->receiverID = reciverID;
		if (new_resala->type != MSG_DATA && new_resala->type != MSG_NULL && new_resala->type != MSG_SHR_MEM)
		{
			new_resala->type = MSG_DATA;
		}

		LIST_INSERT_TAIL(&(local_sando2->messages), new_resala);
		local_sando2->msgsCnt++;
		wakeup_one(&(local_sando2->blockedReceivers));

		release_kspinlock(&(local_sando2->lk));
	}
	release_kspinlock(&(mb->lk));

	return failed_cnt;
}
