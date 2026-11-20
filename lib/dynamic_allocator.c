/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [0] GIVEN FUNCTIONS
//==================================
// [1] INITIALIZE BUDDY FREE LISTS:
//==================================
void buddy_init()
{
	//panic("buddy_init is not implemented yet");

	for (int l = BUDDY_LOWER_LEVEL; l <= BUDDY_UPPER_LEVEL; ++l)
	{
		LIST_INIT(&(freeBlockLists[l]));
	}
}
//====================================
// [2] PRINT SIZE OF FREE LISTS:
//====================================
void PrintFreeBlockLists()
{
	for (int i = BUDDY_LOWER_LEVEL; i <= BUDDY_UPPER_LEVEL; ++i)
	{
		cprintf("Level#%d: %d\n", i, LIST_SIZE(&freeBlockLists[i]));
	}
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//===========================
// [1] GET BLOCK SIZE:
//===========================
__inline__ uint32 get_block_size(void *va)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [1] get_block_size
	//Your code is here

	struct BlockMetaData *meta = (struct BlockMetaData *) ((uint32)va - META_DATA_SIZE);
	return BLOCK_SIZE(meta->level);

	//Comment the following line
	//panic("get_block_size() not implemented");

}
//===========================
// [2] ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 requiredSize)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [2] alloc_block
	//Your code is here
	uint32 bfr_size = requiredSize + META_DATA_SIZE;

	int ur_level = BUDDY_LOWER_LEVEL;

	if (requiredSize == DYN_ALLOC_MAX_SIZE || bfr_size > DYN_ALLOC_MAX_BLOCK_SIZE){
			return NULL;
		}

	while (BLOCK_SIZE(ur_level)<bfr_size){

		ur_level = ur_level + 1;
	}

	struct BlockMetaData *get_hole(int ur_level){
		if (ur_level == (BUDDY_UPPER_LEVEL + 1))
		{
			void *lang_page = create_buddy_space();
			if (lang_page == NULL)
				{return NULL;}
			else{return (struct BlockMetaData *)lang_page;}

	}

	if(LIST_EMPTY(&freeBlockLists[ur_level]))
	{
		struct BlockMetaData *hole = get_hole(ur_level+1);
		if (hole == NULL)
	    	return NULL;
	    struct BlockMetaData *left_buddy = hole;
		struct BlockMetaData *right_buddy = (struct BlockMetaData *)((uint32)hole + BLOCK_SIZE(ur_level));


		left_buddy->level = ur_level;
		left_buddy->is_free = 1;
		right_buddy->level = ur_level;
		right_buddy->is_free = 1;

		LIST_INSERT_TAIL(&freeBlockLists[ur_level],left_buddy);
		LIST_INSERT_TAIL(&freeBlockLists[ur_level],right_buddy);
	}

	struct BlockMetaData *chosen_block = LIST_FIRST(&freeBlockLists[ur_level]);
	LIST_REMOVE(&freeBlockLists[ur_level],chosen_block);
	chosen_block->is_free = 0;

	return chosen_block;
	}
 	 struct BlockMetaData *dizz_block = get_hole(ur_level);
 	 if (dizz_block == NULL)
 	 { return NULL;}

  return(void *)((uint32)dizz_block + META_DATA_SIZE);

	//Comment the following line
	//panic("alloc_block() not implemented");
}

//===================================================
// [3] FREE BLOCK WITH COALESCING:
//===================================================
void free_block(void *va)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [3] free_block
	//Your code is here

	if (va == NULL)
		return;

	struct BlockMetaData *block = (struct BlockMetaData *)((uint32)va - META_DATA_SIZE);
	int ur_level = block->level;

	while (ur_level <= BUDDY_UPPER_LEVEL){

	uint32 buddy_va = ((uint32)block) ^ BLOCK_SIZE(ur_level);
	struct BlockMetaData *buddy = (struct BlockMetaData *)buddy_va;

	if (buddy->is_free == 0 || buddy->level != ur_level)
		break;

	LIST_REMOVE(&freeBlockLists[ur_level],buddy);
	if ((uint32)buddy < (uint32)block){
		block ->level = 0;
		block->is_free = 0;
		block = buddy;
	}
	else
	{
		buddy ->level = 0;
		buddy->is_free = 0;
	}
	ur_level = ur_level + 1;
	}

	if (ur_level > BUDDY_UPPER_LEVEL)
	{
		delete_buddy_space((void*)block);
	}
	else
	{block ->level = ur_level;
	block->is_free = 1;
	LIST_INSERT_TAIL(&freeBlockLists[ur_level],block);
	}

	//Comment the following line
	//panic("free_block() not implemented");
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//

//===========================
// [1] REALLOCATE BLOCK:
//===========================
void *realloc_block(void* va, uint32 newSize)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - realloc_block
	//Your code is here
	//Comment the following line
	panic("realloc_block() Not implemented yet");
}
