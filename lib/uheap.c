#include <inc/lib.h>

//manar's part
//helpers
#define Afree 1
#define Aused 2
#define Abuddy 3
#define pageindex(virtual_address) ((((uint32)(virtual_address))-USER_HEAP_START)/PAGE_SIZE)
#define pageVA(elindex) (USER_HEAP_START+(elindex)*PAGE_SIZE)
struct pagearea{
	uint32 elsize;//num of pages
	uint32 elstatus;
	LIST_ENTRY(pagearea) prev_next_info;
};
LIST_HEAD(PGAreaList,pagearea);
struct PGAreaList elfreeAreas;
struct pagearea PGinfo[NUM_OF_UHEAP_PAGES];

static uint32 reseringPGs(uint32 num){
   struct pagearea *iterrator,*elthat=NULL,*worst=NULL;
   uint32 elindex;
   LIST_FOREACH(iterrator,&elfreeAreas,pagearea){
      if(iterrator->elsize==num){
	     elthat=iterrator;break;
        }
      if(iterrator->elsize >num && (worst==NULL|| iterrator->elsize > worst->elsize)){
	      worst=iterrator;
        }
    }
  if(elthat){
	  LIST_REMOVE(&elfreeAreas,elthat);
	  elindex=elthat-PGinfo;
   }
  else if(worst){
	elindex=worst-PGinfo;
	LIST_REMOVE(&elfreeAreas,worst);
	uint32 elfaddy=worst->elsize-num;
	PGinfo[elindex+num].elsize=elfaddy;
    PGinfo[elindex+num].elstatus=Afree;

    LIST_INSERT_HEAD(&elfreeAreas,&PGinfo[elindex+num]);
  }
  else{
	uint32 elleft=(USER_HEAP_MAX - uheapPageAllocBreak)/PAGE_SIZE;
	if(num>elleft)return 0;
	elindex=pageindex(uheapPageAllocBreak);
	uheapPageAllocBreak+=(num*PAGE_SIZE);
  }
 PGinfo[elindex].elsize=num;
 PGinfo[elindex].elstatus=Aused;

return pageVA(elindex);
}

static void ufreeingPGs(uint32 VA){
	uint32 elindex=pageindex(VA);
	uint32 num=PGinfo[elindex].elsize;
	PGinfo[elindex].elsize=0;
	PGinfo[elindex].elstatus=0;

uint32 next=elindex+num;
struct pagearea *searching;
if(pageVA(next)<uheapPageAllocBreak&&PGinfo[next].elstatus==Afree){
	num=num+PGinfo[next].elsize;
	LIST_REMOVE(&elfreeAreas,&PGinfo[next]);
	PGinfo[next].elsize=0;
	PGinfo[next].elstatus=0;
}
LIST_FOREACH(searching,&elfreeAreas,pagearea){
	uint32 elbefore =searching-PGinfo;
	if(elbefore+searching->elsize==elindex){
		LIST_REMOVE(&elfreeAreas,searching);
		elindex=elbefore;
		num+=searching->elsize;
		searching->elsize=0;
		searching->elstatus=0;break;
	}
}
	if(pageVA(elindex+num)==uheapPageAllocBreak)uheapPageAllocBreak=pageVA(elindex);
	else{
		PGinfo[elindex].elsize=num;
		PGinfo[elindex].elstatus=Afree;
		LIST_INSERT_HEAD(&elfreeAreas,&PGinfo[elindex]);
	}
}
//end of manar's part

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
	//panic("create_buddy_space() is not implemented yet...!!");
    uint32 searching=reseringPGs(1);
	if(searching==0)return NULL;
	PGinfo[pageindex(searching)].elstatus=Abuddy;
	sys_allocate_user_mem(searching,PAGE_SIZE);
	return(void*)searching;
}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void  delete_buddy_space(void *va)
{//TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	//Your code is here
	//Comment the following line
	//panic("delete_buddy_space() is not implemented yet...!!");
    uint32 searching=(uint32)va;
	if(searching<USER_HEAP_START||searching>=uheapPageAllocBreak||(searching%PAGE_SIZE!=0)||PGinfo[pageindex(searching)].elstatus!=Abuddy){
		panic("invalid VA");
	}
	sys_free_user_mem(searching,PAGE_SIZE);
	ufreeingPGs(searching);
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
	//panic("malloc() is not implemented yet...!!");
	void *ptr;
	uint32 num,searching;
	if(size<=DYN_ALLOC_MAX_BLOCK_SIZE){
		ptr=alloc_block(size);
        return(void*)ptr;
	}
	if(size>USER_HEAP_MAX-USER_HEAP_START)return NULL;
    num=ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE;
    searching=reseringPGs(num);
	if(searching==0)return NULL;
	sys_allocate_user_mem(searching,num*PAGE_SIZE);
	return (void*)searching;
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	//Your code is here
	//Comment the following line
	//panic("free() is not implemented yet...!!");
	uint32 searching=(uint32)virtual_address,num;
	if(searching<USER_HEAP_START||searching>=uheapPageAllocBreak)
	panic("invalid VA");
	if(PGinfo[pageindex(ROUNDDOWN(searching,PAGE_SIZE))].elstatus==Abuddy){
		free_block(virtual_address);
	}
	else if(PGinfo[pageindex(ROUNDDOWN(searching,PAGE_SIZE))].elstatus==Aused&&(searching%PAGE_SIZE==0)){
		num=PGinfo[pageindex(ROUNDDOWN(searching,PAGE_SIZE))].elsize;
		sys_free_user_mem(searching,num*PAGE_SIZE);
		ufreeingPGs(searching);
	}
	else{
		panic("invalid VA");
	}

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

	uint32 VirtualAddress = reseringPGs(numberofPGes);
		if (VirtualAddress == 0) { return NULL; }

	int ShareID = sys_create_shared_object(sharedVarName, size, isWritable, (void*)VirtualAddress);

	if (ShareID < 0) {
		    reseringPGs(VirtualAddress);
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

	uint32 VirtualAddress = reseringPGs(numberofPGes);
	if (VirtualAddress == 0) {
			return NULL;
	}
	int ret = sys_get_shared_object(shareID, (void*)VirtualAddress);
	if (ret < 0) {
		ufreeingPGs(VirtualAddress);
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
