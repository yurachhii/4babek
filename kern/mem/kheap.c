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
#define MAGIC 0xA110c8ED
#define hider_size (sizeof(struct alloccheader))
struct kspinlock ellockk;
uint32 elfram2V[0x100000];
#define pageindex(virtual_address) ((((uint32)(virtual_address))-KERNEL_HEAP_START)/PAGE_SIZE)
#define pageVA(elindex) (KERNEL_HEAP_START+(elindex)*PAGE_SIZE)

struct pagearea{
	uint32 elsize;
};
struct freearea{
	uint32 elsize;
	uint32 elstart;
	LIST_ENTRY(freearea)prev_next_info;

};
LIST_HEAD(FAlist,freearea);
struct FAlist elfree;
struct FAlist recyclednodes;
struct freearea nodepool[2*NUM_OF_KHEAP_PAGES];
uint32 pooln;
uint16 pageref[NUM_OF_KHEAP_PAGES];
struct alloccheader{
	uint32 elsize;
	uint32 elmagic;
};
struct pagearea PGinfo[NUM_OF_KHEAP_PAGES];
static struct freearea* getnode(void){
	struct freearea *n;
	if(LIST_FIRST(&recyclednodes)!=NULL){//x node fadya w kanet mosta5dma 'bl keda?
	n=LIST_FIRST(&recyclednodes);//ha5odha
	LIST_REMOVE(&recyclednodes,n);//ha4elha mn elrecycled
	return n;
	}
	if(pooln >=2*NUM_OF_KHEAP_PAGES)panic("nodepool exhausted");//elarr de 5elst
	return &nodepool[pooln++];//renturn current &polln++
}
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
	/*struct FrameInfo *elframme;
	bool maskaelkey = holding_kspinlock(&ellockk);
	if (!maskaelkey) acquire_kspinlock(&ellockk);
	//uint32 *elpttable;
    searching= reseringPGs(1);
    if(searching==0){
    	if (!maskaelkey) release_kspinlock(&ellockk);
        return NULL;
    }
*/
	/*for( searching=kheapPageAllocStart; searching<kheapPageAllocBreak;searching+=PAGE_SIZE){
		struct FrameInfo *A=get_frame_info(ptr_page_directory,searching,&elpttable);
		if(A==NULL){
			thererused=1;
			*/
		/*	allocate_frame(&elframme);
			map_frame(ptr_page_directory, elframme, searching, PERM_WRITEABLE);
			pt_set_page_permissions(ptr_page_directory, searching, PERM_BUDDY, 0);
			elfram2V[to_frame_number(elframme)]=searching;
			if (!maskaelkey) release_kspinlock(&ellockk);
			return (void*)searching;
*/
searching=(uint32)kmalloc(PAGE_SIZE);
if(searching==0)return NULL;
pt_set_page_permissions(ptr_page_directory, searching, PERM_BUDDY, 0);
return (void*)searching;
//if (!maskaelkey) release_kspinlock(&ellockk);
	//return NULL;

}



void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	//Comment the following line
	panic("delete_buddy_space() not implemented");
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

	uint32 online,needed,st,chosen_start,before,after,elpages,pindex,itrend;
	struct freearea *itr,*chosen_area=NULL,*lastfree=NULL,*elnew=NULL;
	if(size==0)return NULL;

    if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
	{
    	if (!maskaelkey) acquire_kspinlock(&ellockk);
    	ptr = alloc_block(size);
    	if (!maskaelkey) release_kspinlock(&ellockk);
		return (void*)ptr;
	}

	 if(size>KERNEL_HEAP_MAX-KERNEL_HEAP_START) return NULL;

     if(size%PAGE_SIZE==0)online=1;
     else online=0;

     needed=online ? size :ROUNDUP(size+hider_size,hider_size);
 	 if (!maskaelkey) acquire_kspinlock(&ellockk);

     LIST_FOREACH(itr ,&elfree,freearea){
    	 itrend= itr->elstart+itr->elsize;//b7seb elend
         st=online ? ROUNDUP(itr->elstart,PAGE_SIZE):itr->elstart;
         if(st>itrend)continue;//aqal mn 8b
         if(itrend-st<needed)continue;//m4 kefaya
         if(st==itr->elstart&&itr->elsize==needed){//elbest
    	     chosen_area=itr;
             chosen_start=st;
             break;
          }
         if(chosen_area==NULL||itr->elsize>chosen_area->elsize){
        	 chosen_area=itr;
        	 chosen_start=st;//w hnkmel searching(worst)
         }

      }

     if(chosen_area==NULL){//hn7lq elbreak
    	 uint32 base;
         lastfree=LIST_LAST(&elfree);
         if(lastfree!=NULL&& lastfree->elstart+lastfree->elsize==kheapPageAllocBreak)
    	      base=lastfree->elstart;
         else
    	      base=kheapPageAllocBreak;

         st=online?ROUNDUP(base,PAGE_SIZE):base;
         if(needed>KERNEL_HEAP_MAX-st){
    	    if (!maskaelkey) release_kspinlock(&ellockk);
    	 	return NULL;
         }
         elpages=ROUNDUP((st+needed)-kheapPageAllocBreak,PAGE_SIZE)/PAGE_SIZE;
         if(elpages>(KERNEL_HEAP_MAX-kheapPageAllocBreak)/PAGE_SIZE){
    	    if (!maskaelkey) release_kspinlock(&ellockk);
    	 	return NULL;
          }
         if(lastfree!=NULL&&lastfree->elstart+lastfree->elsize==kheapPageAllocBreak){
    	    lastfree->elsize+=elpages*PAGE_SIZE;
          }
         else{
    	    elnew=getnode();
    	    elnew->elstart=kheapPageAllocBreak;
    	    elnew->elsize=elpages*PAGE_SIZE;
    	     LIST_INSERT_TAIL(&elfree,elnew);
          }

         kheapPageAllocBreak+=elpages*PAGE_SIZE;
         chosen_area=LIST_LAST(&elfree);
         chosen_start=st;
     }
     //bhndel ellists
     before=chosen_start-chosen_area->elstart;
     after=(chosen_area->elstart+chosen_area->elsize)-(chosen_start+needed);
     if(after==0&&before==0)
	  {
	    LIST_REMOVE(&elfree,chosen_area);
	    LIST_INSERT_HEAD(&recyclednodes,chosen_area);

	  }
     else if(after>0&&before==0){
	    chosen_area->elstart=chosen_start+needed;
	    chosen_area->elsize=after;
     }
     else if(before>0&&after==0){
	   chosen_area->elsize=before;
       //elstart zy ma hya
     }
     else{//before&after>0
	    chosen_area->elsize=before;
	    elnew=getnode();//ba5od node 3shan elafter
	    elnew->elstart=chosen_start+needed;
	    elnew->elsize=after;
	    LIST_INSERT_AFTER(&elfree,chosen_area,elnew);
      }

     for(pindex=pageindex(chosen_start);pindex<=pageindex(chosen_start+needed-1);pindex++){
	    if(pageref[pindex]==0){
		   struct FrameInfo *fi;
		   allocate_frame(&fi);
		   map_frame(ptr_page_directory,fi,pageVA(pindex),PERM_WRITEABLE);
		   pt_set_page_permissions(ptr_page_directory,pageVA(pindex),0,PERM_BUDDY);
		   elfram2V[to_frame_number(fi)]=pageVA(pindex);
	    }
	    pageref[pindex]++;
      }
    if(online){
	    PGinfo[pageindex(chosen_start)].elsize=needed;
	    ptr=(void*)chosen_start;
     }
    else{
	    struct alloccheader *header=(struct alloccheader*)chosen_start;
	    header->elsize=needed;
	    header->elmagic=MAGIC;
	    ptr=(void*)(chosen_start+hider_size);
     }
    if (!maskaelkey) release_kspinlock(&ellockk);
    	 	return ptr;



}

void kfree(void* virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	//Comment the following line
	panic("kfree() not implemented");

	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #FREED PAGES) IS REQUIRED */

}

unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [8] kheap_physical_address
	//Your code is here
	//Comment the following line
	panic("kheap_physical_address() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [9] kheap_virtual_address
	//Your code is here
	//Comment the following line
	//panic("kheap_virtual_address() is not implemented yet...!!");
	uint32 elfremoz = PPN(physical_address);
	if(elfremoz>=number_of_frames){
		return 0;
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
