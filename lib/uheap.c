#include <inc/lib.h>

#define U_FREE 1
#define U_USED 2
#define upageindex(va) ((((uint32)(va)) - USER_HEAP_START) / PAGE_SIZE)
#define upageVA(elindex) (USER_HEAP_START + (elindex) * PAGE_SIZE)

struct upagearea {
	uint32 elsize;
	uint32 elstatus;
	LIST_ENTRY(upagearea) prev_next_info;
};

LIST_HEAD(UPGAreaList, upagearea);
static struct UPGAreaList ufreeAreas;
static struct upagearea uPGinfo[NUM_OF_UHEAP_PAGES];
static bool UheaplistInitialized = 0;

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#2] USER HEAP - [0] GIVEN FUNCTION
int __firstTimeFlag = 1;
void uheap_init()
{
	if(__firstTimeFlag)
	{
		buddy_init();
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = USER_HEAP_START;
		uheapPageAllocBreak = USER_HEAP_START;
		__firstTimeFlag = 0;
	}
}

//==================================================================================//
//============================== HELPER FUNCTIONS ===================================//
//==================================================================================//
//A helper Function for reserving Pages in user heap
static uint32 u_reservingPGs(uint32 num_pages)
{
	if (!UheaplistInitialized) {
		LIST_INIT(&ufreeAreas);
		UheaplistInitialized = 1;
	}

	struct upagearea *Itr = NULL;
	struct upagearea *EXACT = NULL;
	struct upagearea *WORST = NULL;

	LIST_FOREACH(Itr, &ufreeAreas, upagearea) {
		if (Itr->elsize == num_pages) {
			EXACT = Itr;
			break;
		}
		if (Itr->elsize > num_pages) {
			if (WORST == NULL || Itr->elsize > WORST->elsize) {
				WORST = Itr;
			}
		}
	}

	//Exact fit
	if (EXACT != NULL) {
		LIST_REMOVE(&ufreeAreas, EXACT);
		EXACT->elstatus = U_USED;
		uint32 elindex = EXACT - uPGinfo;
		return upageVA(elindex);
	}

	//Worst Fit
	if (WORST != NULL) {
		uint32 elindex = WORST - uPGinfo;
		uint32 rem_pages = WORST->elsize - num_pages;

		LIST_REMOVE(&ufreeAreas, WORST);
		WORST->elsize = num_pages;
		WORST->elstatus = U_USED;

		uint32 rem_index = elindex + num_pages;
		uPGinfo[rem_index].elsize = rem_pages;
		uPGinfo[rem_index].elstatus = U_FREE;
		LIST_INSERT_HEAD(&ufreeAreas, &uPGinfo[rem_index]);

		return upageVA(elindex);
	}

	//Extend the break
	uint32 neededsize = num_pages * PAGE_SIZE;
	if (neededsize > USER_HEAP_MAX - uheapPageAllocBreak) {
		return 0; // Not enough virtual space in User Heap
	}

	uint32 va = uheapPageAllocBreak;
	uint32 elindex = upageindex(va);
	uPGinfo[elindex].elsize = num_pages;
	uPGinfo[elindex].elstatus = U_USED;
	uheapPageAllocBreak += neededsize;

	return va;
}

//A helper function for freeing pages in user heap, again.
static uint32 u_freeingPGs(uint32 va)
{
	uint32 elindex = upageindex(va);
	uint32 originalNUM = uPGinfo[elindex].elsize;
	uint32 num = originalNUM;

	uPGinfo[elindex].elsize = 0;
	uPGinfo[elindex].elstatus = 0;

	uint32 NextIndex = elindex + num;
	if (upageVA(NextIndex) < uheapPageAllocBreak && uPGinfo[NextIndex].elstatus == U_FREE) {
		num += uPGinfo[NextIndex].elsize;
		LIST_REMOVE(&ufreeAreas, &uPGinfo[NextIndex]);
		uPGinfo[NextIndex].elsize = 0;
		uPGinfo[NextIndex].elstatus = 0;
	}

	struct upagearea *Itr;
	LIST_FOREACH(Itr, &ufreeAreas, upagearea) {
		uint32 PreviousIndex = Itr - uPGinfo;
		if (PreviousIndex + Itr->elsize == elindex) {
			LIST_REMOVE(&ufreeAreas, Itr);
			elindex = PreviousIndex;
			num += Itr->elsize;
			Itr->elsize = 0;
			Itr->elstatus = 0;
			break;
		}
	}

	if (upageVA(elindex + num) == uheapPageAllocBreak) {
		uheapPageAllocBreak = upageVA(elindex);
	} else {
		uPGinfo[elindex].elsize = num;
		uPGinfo[elindex].elstatus = U_FREE;
		LIST_INSERT_HEAD(&ufreeAreas, &uPGinfo[elindex]);
	}

	return originalNUM;
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
//=================================
// [1] CREATE NEW BUDDY SPACE:
//=================================
void* create_buddy_space()
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [1] create_buddy_space
	//Your code is here
	//Comment the following line
	panic("create_buddy_space() is not implemented yet...!!");
}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	//Your code is here
	//Comment the following line
	panic("delete_buddy_space() is not implemented yet...!!");
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
//=================================
// [3] ALLOCATE SPACE IN USER HEAP:
//=================================

void* malloc(uint32 size)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================
	//TODO: [PROJECT'26.IM#2] USER HEAP - [3] malloc
	//Your code is here
	//Comment the following line
	panic("malloc() is not implemented yet...!!");
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	//Your code is here
	//Comment the following line
	panic("free() is not implemented yet...!!");
}

//=================================
// [5] ALLOCATE SHARED VARIABLE:
//=================================
void* smalloc(char *sharedVarName, uint32 size, uint8 isWritable)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [3] smalloc
	//Your code is here
	//Comment the following line
	//panic("smalloc() is not implemented yet...!!");
	uint32 RequiredSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numberofPGes = RequiredSize / PAGE_SIZE;

	uint32 VirtualAddress = u_reservingPGs(numberofPGes);
		if (VirtualAddress == 0) { return NULL; }

	int ShareID = sys_create_shared_object(sharedVarName, size, isWritable, (void*)VirtualAddress);

	if (ShareID < 0) {
			u_freeingPGs(VirtualAddress);
			return NULL;
	}
	return (void*)VirtualAddress;
}

//========================================
// [6] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void* sget(int32 ownerEnvID, char *sharedVarName)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [5] sget
	//Your code is here
	//Comment the following line
	//panic("sget() is not implemented yet...!!");
	int size = 0;
	int shareID = sys_get_share_info(ownerEnvID, sharedVarName, &size);
	if (shareID < 0 || size == 0) {
		return NULL;
	}
	uint32 RequiredSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numberofPGes = RequiredSize / PAGE_SIZE;

	uint32 VirtualAddress = u_reservingPGs(numberofPGes);
	if (VirtualAddress == 0) {
			return NULL;
	}
	int ret = sys_get_shared_object(shareID, (void*)VirtualAddress);
	if (ret < 0) {
		u_freeingPGs(VirtualAddress);
		return NULL;
	}

	return (void*)VirtualAddress;
}


//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=================================
// FREE SHARED VARIABLE:
//=================================
void sfree(void* virtual_address)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [3] Free Shared Variables (sfree)
	//Your code is here
	//Comment the following line
	panic("sfree() is not implemented yet...!!");
}
