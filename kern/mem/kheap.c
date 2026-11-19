#include "kheap.h"

#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"
#include "../conc/ksemaphore.h"
#include <kern/cpu/cpu.h>
#ifndef PERM_BUDDY
#define PERM_BUDDY 0x400
#endif
struct kspinlock ellockk;
uint32 elfram2V[0x100000];
#define Afree 1
#define Aused 2
#define pageindex(virtual_address) ((((uint32)(virtual_address))-KERNEL_HEAP_START)/PAGE_SIZE)
#define pageVA(elindex) (KERNEL_HEAP_START+(elindex)*PAGE_SIZE)
struct pagearea{
	uint32 elsize;//num of pages
	uint32 elstatus;
	LIST_ENTRY(pagearea) prev_next_info;
};
LIST_HEAD(PGAreaList,pagearea);
struct PGAreaList elfreeAreas;
struct pagearea PGinfo[NUM_OF_KHEAP_PAGES];

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [0] GIVEN FUNCTIONS
//==============================================
// [1] INITIALIZE KERNEL HEAP:
//==============================================
void kheap_init()
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		buddy_init();
		set_kheap_strategy(KHP_PLACE_CUSTOMFIT);
		kheapPageAllocStart = KERNEL_HEAP_START;
		kheapPageAllocBreak = KERNEL_HEAP_START;
	}
	//==================================================================================
	//==================================================================================
}
/************************************************************************************/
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
	uint32 elleft=(KERNEL_HEAP_MAX - kheapPageAllocBreak)/PAGE_SIZE;
	if(num>elleft)return 0;
	elindex=pageindex(kheapPageAllocBreak);
	kheapPageAllocBreak+=(num*PAGE_SIZE);
  }
 PGinfo[elindex].elsize=num;
 PGinfo[elindex].elstatus=Aused;//طيب و باقي البيجز ليه مش بيتعملوا انهم بقوا يوسد

return pageVA(elindex);
}
static void freeingPGes(uint32 va)
{
	uint32 elindex = pageindex(va);
	uint32 num = PGinfo[elindex].elsize;

	PGinfo[elindex].elsize = 0; PGinfo[elindex].elstatus = 0;

	uint32 NextIndex = elindex + num;
	if (pageVA(NextIndex) < kheapPageAllocBreak && PGinfo[NextIndex].elstatus == Afree) {
		num += PGinfo[NextIndex].elsize;
		LIST_REMOVE(&elfreeAreas, &PGinfo[NextIndex]);
		PGinfo[NextIndex].elsize = 0; PGinfo[NextIndex].elstatus = 0;
	}

	struct pagearea *Iterator;
	LIST_FOREACH(Iterator, &elfreeAreas, pagearea) {
		uint32 PreviousIndex = Iterator - PGinfo;
		if (PreviousIndex + Iterator->elsize == elindex) {
			LIST_REMOVE(&elfreeAreas, Iterator);
			elindex = PreviousIndex;
			num += Iterator->elsize;
			Iterator->elsize = 0; Iterator->elstatus = 0;
			break;
		}
	}

	if (pageVA(elindex + num) == kheapPageAllocBreak) {
		kheapPageAllocBreak = pageVA(elindex); } else {
		PGinfo[elindex].elsize = num;
		PGinfo[elindex].elstatus = Afree;
		LIST_INSERT_HEAD(&elfreeAreas, &PGinfo[elindex]);
	}
} 
//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
void* create_buddy_space()
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [4] create_buddy_space
	//Your code is here
	//Comment the following line
	//panic("create_buddy_space() not implemented");
	uint32 searching;
	//bool thererused=0;
	//int allocatingtmam;
	//int elmapingtmam;
	struct FrameInfo *elframme;//
	bool maskaelkey = holding_kspinlock(&ellockk);
	if (!maskaelkey) acquire_kspinlock(&ellockk);
	//uint32 *elpttable;
    searching= reseringPGs(1);
    if(searching==0){
    	if (!maskaelkey) release_kspinlock(&ellockk);
        return NULL;
    }

	/*for( searching=kheapPageAllocStart; searching<kheapPageAllocBreak;searching+=PAGE_SIZE){
		struct FrameInfo *A=get_frame_info(ptr_page_directory,searching,&elpttable);
		if(A==NULL){
			thererused=1;
			*/
			allocate_frame(&elframme);
			map_frame(ptr_page_directory, elframme, searching, PERM_WRITEABLE);
			pt_set_page_permissions(ptr_page_directory, searching, PERM_BUDDY, 0);
			elfram2V[to_frame_number(elframme)]=searching;
			if (!maskaelkey) release_kspinlock(&ellockk);
			return (void*)searching;

	//if (!maskaelkey) release_kspinlock(&ellockk);
	//return NULL;

}



void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	//Comment the following line
	//panic("delete_buddy_space() not implemented");
    uint32 VirtualAddrress = (uint32)va;

    if (va == NULL || VirtualAddrress < kheapPageAllocStart || VirtualAddrress >= kheapPageAllocBreak || (VirtualAddrress % PAGE_SIZE != 0)) {
	  panic("Invalid VirtualAdress");
    }

bool maskaelkey = holding_kspinlock(&ellockk);
if (!maskaelkey) { acquire_kspinlock(&ellockk); }

uint32 perms = pt_get_page_permissions(ptr_page_directory, VirtualAddrress);
if (perms==(uint32)-1||!(perms & PERM_PRESENT) || !(perms & PERM_BUDDY)) {
	if (!maskaelkey) { release_kspinlock(&ellockk); }
	panic("Not A Buddy Page System");
}

uint32 *PointerElPageTable = NULL;
struct FrameInfo *elframme = get_frame_info(ptr_page_directory, VirtualAddrress, &PointerElPageTable);
if (elframme != NULL) {
	elfram2V[to_frame_number(elframme)] = 0;
}

pt_set_page_permissions(ptr_page_directory, VirtualAddrress, 0, PERM_BUDDY);
unmap_frame(ptr_page_directory, VirtualAddrress);
freeingPGes(VirtualAddrress);

if (!maskaelkey) { release_kspinlock(&ellockk); }
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
void* kmalloc(unsigned int size)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [6] kmalloc
	//Your code is here
	//Comment the following line
	//kpanic_into_prompt("kmalloc() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #ALLOCATED
	  PAGES) IS REQUIRED */
	bool maskaelkey = holding_kspinlock(&ellockk);
	void *ptr;
	struct FrameInfo *elframme;
    uint32 elsearching ,itr ,address;
    if(size==0){
	  return NULL;
     }

    if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
	{
    	if (!maskaelkey) acquire_kspinlock(&ellockk);
    	ptr = alloc_block(size);
    	if (!maskaelkey) release_kspinlock(&ellockk);
		return (void*)ptr;
	}

    else{
	    if(size>KERNEL_HEAP_MAX-KERNEL_HEAP_START){
		  return NULL;
	     }

    	uint32 num=ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE;
	    if(!maskaelkey)acquire_kspinlock(&ellockk);
	    elsearching =reseringPGs(num);
	    if(elsearching==0){
		    if(!maskaelkey)release_kspinlock(&ellockk);
		    return NULL;
	    }
	    for( itr=0;itr<num ;itr++){
			    
	        	address=elsearching+itr*PAGE_SIZE;
	        	allocate_frame(&elframme);
	        	map_frame(ptr_page_directory,elframme,address,PERM_WRITEABLE);
				pt_set_page_permissions(ptr_page_directory, address,0, PERM_BUDDY);
	        	elfram2V[to_frame_number(elframme)]=address;
	        }
	        if(!maskaelkey)release_kspinlock(&ellockk);
	        return (void*)elsearching;
     }

}

void kfree(void* virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	//Comment the following line
	//panic("kfree() not implemented");
    uint32 va = (uint32)virtual_address;

if (virtual_address == NULL || va < kheapPageAllocStart || va >= kheapPageAllocBreak) {
	panic("Invalid VirtualAddress");
}

bool maskaelkey = holding_kspinlock(&ellockk);
if (!maskaelkey) { acquire_kspinlock(&ellockk); }

uint32 perms = pt_get_page_permissions(ptr_page_directory, va);
if (perms==(uint32)-1||!(perms & PERM_PRESENT)) {
	if (!maskaelkey) release_kspinlock(&ellockk);
	panic("Already Unmapped Address");
}

if (perms & PERM_BUDDY) {
	free_block(virtual_address);
	if (!maskaelkey) release_kspinlock(&ellockk);
	return;
}

if (va % PAGE_SIZE != 0) {
	if (!maskaelkey) release_kspinlock(&ellockk);
	panic("NOT Page Alinged");
}

uint32 elindex = pageindex(va);
if (PGinfo[elindex].elstatus != Aused) {
	if (!maskaelkey) release_kspinlock(&ellockk);
	panic("invalid Block Start");
}

uint32 num = PGinfo[elindex].elsize;
uint32 *eltabel = NULL;

for (uint32 i = 0; i < num; i++) {
	uint32 address = va + i * PAGE_SIZE;
	struct FrameInfo *elframme = get_frame_info(ptr_page_directory, address, &eltabel);
	if (elframme != NULL) {
		elfram2V[to_frame_number(elframme)] = 0;
	}
	unmap_frame(ptr_page_directory, address);
}

freeingPGes(va);

if (!maskaelkey) { release_kspinlock(&ellockk); }
	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #FREED PAGES) IS REQUIRED */

}

unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [8] kheap_physical_address
	//Your code is here
	//Comment the following line
	//panic("kheap_physical_address() is not implemented yet...!!");
    uint32 *PointerElPageTable = NULL;
get_page_table(ptr_page_directory, virtual_address, &PointerElPageTable);

if(PointerElPageTable == NULL) {
	return 0;
}

//Tani 5atwa, get the address of the start of the page. again, if it exists.
uint32 pte = PointerElPageTable[PTX(virtual_address)];

if (!(pte & PERM_PRESENT)) {
		return 0;
	}

// start of the frame then offset. XOXO
uint32 ELFrameAddress = pte & 0xFFFFF000;
uint32 Offset = virtual_address & 0x00000FFF;

return(ELFrameAddress + Offset);
	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [9] kheap_virtual_address
	//Your code is here
	//Comment the following line
	//panic("kheap_virtual_address() is not implemented yet...!!");
	uint32 elfremoz = PPN(physical_address);//اشوف حتة ال 0اندكس و ال1 اندكس
	if(elfremoz>=number_of_frames){
		return 0;//مفروض ماشية زيرو اندكس .طب فوق لما بحسب الفريم نمبر بحسبه زيرو اندكس
	}
	uint32 elbase= elfram2V[elfremoz];
	if(elbase==0){
		return 0;
	}
	uint32 *eltabel;
	struct FrameInfo *elfi=get_frame_info(ptr_page_directory,elbase,&eltabel);
	if(elfi==NULL || to_frame_number(elfi)!=elfremoz)return 0;
	return (elbase+PGOFF(physical_address));
	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//
// krealloc():

//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to kmalloc().
//	A call with new_size = zero is equivalent to kfree().
void *krealloc(void *virtual_address, uint32 new_size)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - krealloc
	//Your code is here
	//Comment the following line
	panic("krealloc() is not implemented yet...!!");
}
