#include <inc/memlayout.h>
#include "shared_memory_manager.h"

#include <inc/mmu.h>
#include <inc/error.h>
#include <inc/string.h>
#include <inc/assert.h>
#include <inc/queue.h>
#include <inc/syscall.h>
#include <inc/environment_definitions.h>
#include <kern/cpu/cpu.h>
#include <kern/proc/user_environment.h>
#include "kheap.h"
#include "memory_manager.h"

void free_share(struct Share* ptrShare);
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size, uint8 isWritable);

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [0] GIVEN FUNCTIONS
//===========================
// [1] INITIALIZE SHARES:
//===========================
//Initialize the list and the corresponding lock
void sharing_init()
{
#if USE_KHEAP
	LIST_INIT(&AllShares.shares_list) ;
	init_kspinlock(&AllShares.shareslock, "shares lock");
	//init_sleeplock(&AllShares.sharessleeplock, "shares sleep lock");
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
//===========================
// [2] Allocate ShareHandle:
//===========================
//Allocate ShareHandle object from the local storage of the given env
//Return:
//	a) if found: new ShareHandle object
//	b) else: NULL
struct ShareHandle* allocate_share_handle(struct Env* e)
{
	struct ShareHandle* handle = LIST_FIRST(&(e->__fshl__));
	if (handle == NULL) return NULL;
	LIST_REMOVE(&(e->__fshl__), handle);
	return handle;
}
//===========================
// [3] Free ShareHandle:
//===========================
//Free ShareHandle object by adding it to the local storage of the given env
void free_share_handle(struct Env* e, struct ShareHandle* shareHandle)
{
	if (shareHandle == NULL) return ;
	memset(shareHandle, 0, sizeof(struct ShareHandle));
	LIST_INSERT_HEAD(&(e->__fshl__), shareHandle);
}
//=========================
// [4] Find Share Object:
//=========================
//Search for the given shared object in the "shareHandles" of the owner env
//Return:
//	a) if found: ID of the shared object
//	b) else: E_SHARED_MEM_NOT_EXISTS
int find_share(int32 ownerID, char* name)
{
#if USE_KHEAP
	struct Env* ownerEnv;
	envid2env(ownerID, &ownerEnv, 0);

	int ret = E_SHARED_MEM_NOT_EXISTS;
	struct ShareHandle* shrHandle = NULL;
	acquire_kspinlock(&(ownerEnv->shareHandles.handleslock));
	{
		LIST_FOREACH(shrHandle, &(ownerEnv->shareHandles.share_handles_list), ShareHandle)
		{
			//cprintf("shared var name = %s compared with %s\n", name, shr->name);
			if(strcmp(name, shrHandle->name)==0)
			{
				//cprintf("%s found\n", name);
				ret = shrHandle->ID;
				break;
			}
		}
	}
	release_kspinlock(&(ownerEnv->shareHandles.handleslock));
	return ret;
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
/************************************************************************************/


//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

//=====================================
// [1] Alloc & Initialize Share Object:
//=====================================
//Allocates a new shared object and initialize its member
//It dynamically creates the "framesStorage"
//Return: allocatedObject (pointer to struct Share) passed by reference
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size, uint8 isWritable)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [1] alloc_share
	//Your code is here
	//Comment the following line
	//panic("alloc_share() is not implemented yet...!!");
	struct Share* NewShare = (struct Share*)kmalloc(sizeof(struct Share));
	if(NewShare == NULL) return NULL;

	NewShare->references = 1;
	NewShare->ID = (int32)((uint32)NewShare & 0x7FFFFFFF);
	NewShare->ownerID = ownerID;
	NewShare->size = size;
	NewShare->isWritable = isWritable;
	//NewShare->name = sizeof(NewShare->name); //error???
	strncpy(NewShare->name, shareName, sizeof(NewShare->name) - 1);
	NewShare->name[sizeof(NewShare->name) - 1] = '\0';

	uint32 NumofPages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	NewShare->framesStorage = (struct FrameInfo**)kmalloc(NumofPages * sizeof(struct FrameInfo*));
	if(NewShare->framesStorage == NULL) { kfree(NewShare); return NULL; }

	memset(NewShare->framesStorage, 0, NumofPages * sizeof(struct FrameInfo*));

	return NewShare;
}


//=========================
// [2] Create Share Object:
//=========================
int create_shared_object(int32 ownerID, char* shareName, uint32 size, uint8 isWritable, void* virtual_address)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [4] create_shared_object
	//Your code is here
	//Comment the following line
	//panic("create_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment
	if (myenv == NULL) { return E_NO_SHARE; }

	acquire_kspinlock(&(myenv->shareHandles.handleslock));

	//checking if the name already there.
	struct ShareHandle* iter = NULL;
		LIST_FOREACH(iter, &(myenv->shareHandles.share_handles_list), ShareHandle) {
			if (strcmp(iter->name, shareName) == 0) {
				release_kspinlock(&(myenv->shareHandles.handleslock));
				return E_SHARED_MEM_EXISTS;
			}
		}
	if (LIST_EMPTY(&(myenv->__fshl__))) { //checks if there's nothing to remove from the list.
			release_kspinlock(&(myenv->shareHandles.handleslock));
			return E_NO_SHARE_HANDLE;
	}
	struct ShareHandle* handle = LIST_FIRST(&(myenv->__fshl__));
	LIST_REMOVE(&(myenv->__fshl__), handle);

	//init the share object.
	struct Share* NewShare = alloc_share(ownerID, shareName, size, isWritable);
	if (NewShare == NULL) {
		LIST_INSERT_HEAD(&(myenv->__fshl__), handle);
		release_kspinlock(&(myenv->shareHandles.handleslock));
		return E_NO_SHARE;
	}
	handle->ID = NewShare->ID;
	strncpy(handle->name, shareName, sizeof(handle->name) - 1);
	handle->name[sizeof(handle->name) - 1] = '\0';
	LIST_INSERT_HEAD(&(myenv->shareHandles.share_handles_list), handle);

	release_kspinlock(&(myenv->shareHandles.handleslock));

	acquire_kspinlock(&AllShares.shareslock);
	LIST_INSERT_HEAD(&(AllShares.shares_list), NewShare);
	release_kspinlock(&AllShares.shareslock);

	uint32 numberofpages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	uint32 virtual_ad = (uint32)virtual_address;

	for (uint32 i = 0; i < numberofpages; i++) {
			struct FrameInfo* frame = NULL;
			int ret = allocate_frame(&frame);
			if (ret != 0 || frame == NULL) {
				// Rollback previously mapped frames
				for (uint32 j = 0; j < i; j++) {
					unmap_frame(myenv->env_page_directory, virtual_ad + j * PAGE_SIZE);
				}
				// Remove from global shares_list
				acquire_kspinlock(&AllShares.shareslock);
				LIST_REMOVE(&(AllShares.shares_list), NewShare);
				release_kspinlock(&AllShares.shareslock);

				// Remove handle and return it to free list
				acquire_kspinlock(&(myenv->shareHandles.handleslock));
				LIST_REMOVE(&(myenv->shareHandles.share_handles_list), handle);
				LIST_INSERT_HEAD(&(myenv->__fshl__), handle);
				release_kspinlock(&(myenv->shareHandles.handleslock));

				kfree(NewShare->framesStorage);
				kfree(NewShare);
				return E_NO_SHARE;
			}

			map_frame(myenv->env_page_directory, frame, virtual_ad + i * PAGE_SIZE, PERM_USER | PERM_WRITEABLE);
			NewShare->framesStorage[i] = frame;
		}

		return NewShare->ID;
}

//==============================
// [3] Get Info of Share Object:
//==============================
int get_share_info(int32 ownerID, char* shareName, int *size)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [2] get_share_info
	//Your code is here
	//Comment the following line
	//panic("get_share_info() is not implemented yet...!!");
	struct Env* OwnerEnv = NULL;
		int PointertoEnv = envid2env(ownerID, &OwnerEnv, 0);
		if (PointertoEnv != 0 || OwnerEnv == NULL) {
			if (size != NULL) *size = 0;
			return E_SHARED_MEM_NOT_EXISTS;
		}
	acquire_kspinlock(&(OwnerEnv->shareHandles.handleslock));

		struct ShareHandle* handle = NULL;
		LIST_FOREACH(handle, &(OwnerEnv->shareHandles.share_handles_list), ShareHandle) {
			if (strcmp(handle->name, shareName) == 0) {
				struct Share* share = (struct Share*)((uint32)handle->ID | 0x80000000);
				int32 found_id = handle->ID;
				if (size != NULL) *size = share->size;

				release_kspinlock(&(OwnerEnv->shareHandles.handleslock));
				return found_id;
			}
		}

		release_kspinlock(&(OwnerEnv->shareHandles.handleslock));
		if (size != NULL) *size = 0;
		return E_SHARED_MEM_NOT_EXISTS;
}

//======================
// [4] Get Share Object:
//======================
int get_shared_object(int shareID, void* virtual_address)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [6] get_shared_object
	//Your code is here
	//Comment the following line
	//panic("get_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment
	if (myenv == NULL || shareID < 0) { return E_SHARED_MEM_NOT_EXISTS; }

	struct Share* ShareOB = (struct Share*)((uint32)shareID | 0x80000000);

	acquire_kspinlock(&AllShares.shareslock);

	bool Flag = 0;
		struct Share* iter = NULL;
		LIST_FOREACH(iter, &(AllShares.shares_list), Share) {
			if (iter == ShareOB && iter->ID == shareID) {
				Flag = 1;
				break;
			}
		}
	if (!Flag) {
			release_kspinlock(&AllShares.shareslock);
			return E_SHARED_MEM_NOT_EXISTS;
		}
	uint32 NumOFPages = ROUNDUP(ShareOB->size, PAGE_SIZE) / PAGE_SIZE;
	uint32 va = (uint32)virtual_address;
	uint32 perms = PERM_USER | (ShareOB->isWritable ? PERM_WRITEABLE : 0);

	for (uint32 i = 0; i < NumOFPages; i++) {
			map_frame(myenv->env_page_directory, ShareOB->framesStorage[i], va + i * PAGE_SIZE, perms);
		}
	ShareOB->references++;

	release_kspinlock(&AllShares.shareslock);
	return 0;

}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=========================
// [1] Delete Share Object:
//=========================
//delete the given shared object from the "shares_list"
//it should free its framesStorage and the share object itself
void free_share(struct Share* ptrShare)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [4] free_share
	//Your code is here
	//Comment the following line
	panic("free_share() is not implemented yet...!!");
}

//=========================
// [2] Free Share Object:
//=========================
int delete_shared_object(struct Env* e, int shareID, void *startVA)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [5] delete_shared_object
	//Your code is here
	//Comment the following line
	panic("delete_shared_object() is not implemented yet...!!");
}
