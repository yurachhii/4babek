/*
 * fault_handler.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include "trap.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/mem/memory_manager.h>
#include <kern/mem/kheap.h>

//2014 Test Free(): Set it to bypass the PAGE FAULT on an instruction with this length and continue executing the next one
// 0 means don't bypass the PAGE FAULT
uint8 bypassInstrLength = 0;

//===============================
// REPLACEMENT STRATEGIES
//===============================
//2020
void setPageReplacmentAlgorithmLRU(int LRU_TYPE)
{
	assert(LRU_TYPE == PG_REP_LRU_TIME_APPROX || LRU_TYPE == PG_REP_LRU_LISTS_APPROX);
	_PageRepAlgoType = LRU_TYPE ;
}
void setPageReplacmentAlgorithmCLOCK(){_PageRepAlgoType = PG_REP_CLOCK;}
void setPageReplacmentAlgorithmFIFO(){_PageRepAlgoType = PG_REP_FIFO;}
void setPageReplacmentAlgorithmModifiedCLOCK(){_PageRepAlgoType = PG_REP_MODIFIEDCLOCK;}
/*2018*/ void setPageReplacmentAlgorithmDynamicLocal(){_PageRepAlgoType = PG_REP_DYNAMIC_LOCAL;}
/*2021*/ void setPageReplacmentAlgorithmNchanceCLOCK(int PageWSMaxSweeps){_PageRepAlgoType = PG_REP_NchanceCLOCK;  page_WS_max_sweeps = PageWSMaxSweeps;}
/*2024*/ void setFASTNchanceCLOCK(bool fast){ FASTNchanceCLOCK = fast; };
/*2025*/ void setPageReplacmentAlgorithmOPTIMAL(){ _PageRepAlgoType = PG_REP_OPTIMAL; };

//2020
uint32 isPageReplacmentAlgorithmLRU(int LRU_TYPE){return _PageRepAlgoType == LRU_TYPE ? 1 : 0;}
uint32 isPageReplacmentAlgorithmCLOCK(){if(_PageRepAlgoType == PG_REP_CLOCK) return 1; return 0;}
uint32 isPageReplacmentAlgorithmFIFO(){if(_PageRepAlgoType == PG_REP_FIFO) return 1; return 0;}
uint32 isPageReplacmentAlgorithmModifiedCLOCK(){if(_PageRepAlgoType == PG_REP_MODIFIEDCLOCK) return 1; return 0;}
/*2018*/ uint32 isPageReplacmentAlgorithmDynamicLocal(){if(_PageRepAlgoType == PG_REP_DYNAMIC_LOCAL) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmNchanceCLOCK(){if(_PageRepAlgoType == PG_REP_NchanceCLOCK) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmOPTIMAL(){if(_PageRepAlgoType == PG_REP_OPTIMAL) return 1; return 0;}

//===============================
// PAGE BUFFERING
//===============================
void enableModifiedBuffer(uint32 enableIt){_EnableModifiedBuffer = enableIt;}
uint8 isModifiedBufferEnabled(){  return _EnableModifiedBuffer ; }

void enableBuffering(uint32 enableIt){_EnableBuffering = enableIt;}
uint8 isBufferingEnabled(){  return _EnableBuffering ; }

void setModifiedBufferLength(uint32 length) { _ModifiedBufferLength = length;}
uint32 getModifiedBufferLength() { return _ModifiedBufferLength;}

//===============================
// FAULT HANDLERS
//===============================

//==================
// [0] INIT HANDLER:
//==================
void fault_handler_init()
{
	//setPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX);
	setPageReplacmentAlgorithmFIFO();
}
//==================
// [1] MAIN HANDLER:
//==================
/*2022*/
uint32 last_eip = 0;
uint32 before_last_eip = 0;
uint32 last_fault_va = 0;
uint32 before_last_fault_va = 0;
int8 num_repeated_fault  = 0;
extern uint32 sys_calculate_free_frames() ;

struct Env* last_faulted_env = NULL;
void fault_handler(struct Trapframe *tf)
{
	/******************************************************/
	// Read processor's CR2 register to find the faulting address
	uint32 fault_va = rcr2();
	//cprintf("************Faulted VA = %x************\n", fault_va);
	//	print_trapframe(tf);
	/******************************************************/

	//If same fault va for 3 times, then panic
	//UPDATE: 3 FAULTS MUST come from the same environment (or the kernel)
	struct Env* cur_env = get_cpu_proc();

	if (last_fault_va == fault_va && last_faulted_env == cur_env)
	{
		num_repeated_fault++ ;
		if (num_repeated_fault == 3)
		{
			print_trapframe(tf);
			panic("Failed to handle fault! fault @ at va = %x from eip = %x causes va (%x) to be faulted for 3 successive times\n", before_last_fault_va, before_last_eip, fault_va);
		}
	}
	else
	{
		before_last_fault_va = last_fault_va;
		before_last_eip = last_eip;
		num_repeated_fault = 0;
	}
	last_eip = (uint32)tf->tf_eip;
	last_fault_va = fault_va ;
	last_faulted_env = cur_env;
	/******************************************************/

	//2017: Check stack overflow for Kernel
	int userTrap = 0;
	if ((tf->tf_cs & 3) == 3) {
		userTrap = 1;
	}

	if (!userTrap)
	{
		struct CpuInfo* c = mycpu();
		//cprintf("trap from KERNEL\n");
		if (cur_env && fault_va >= (uint32)cur_env->kstack && fault_va < (uint32)cur_env->kstack + PAGE_SIZE)
			panic("User Kernel Stack: overflow exception!");
		else if (fault_va >= (uint32)c->stack && fault_va < (uint32)c->stack + PAGE_SIZE)
			panic("Sched Kernel Stack of CPU #%d: overflow exception!", c - cpus);
#if USE_KHEAP
		if (fault_va >= KERNEL_HEAP_MAX)
			panic("Kernel: heap overflow exception!");
#endif
	}
	//2017: Check stack underflow for User
	else
	{
		//cprintf("trap from USER\n");
		if (fault_va >= USTACKTOP && fault_va < USER_TOP)
			panic("User: stack underflow exception!");
	}

	//get a pointer to the environment that caused the fault at runtime
	struct Env* faulted_env = cur_env;
	if (faulted_env == NULL)
	{
		cprintf("\nFaulted VA = %x\n", fault_va);
		print_trapframe(tf);
		panic("faulted env == NULL!");
	}
	//check the faulted address, is it a table or not ?
	//If the directory entry of the faulted address is NOT PRESENT then
	if ( (faulted_env->env_page_directory[PDX(fault_va)] & PERM_PRESENT) != PERM_PRESENT)
	{
		// we have a table fault =============================================================
		//		cprintf("[%s] user TABLE fault va %08x\n", curenv->prog_name, fault_va);
		//		print_trapframe(tf);

		faulted_env->tableFaultsCounter ++ ;

		//cprintf("table fault @va = %x, from env %s - %d\n", fault_va, faulted_env->prog_name, faulted_env->env_id);
		//print_trapframe(tf);

		table_fault_handler(faulted_env, fault_va);
	}
	else
	{
		if (userTrap)
		{
			/*============================================================================================*/
			//TODO: [PROJECT'26.GM#3] FAULT HANDLER I - [11] Check for invalid pointers
			//(e.g. pointing to unmarked user heap page, kernel or wrong access rights),
			//your code is here


		    //second case points to kernel
		    if (fault_va >= USER_LIMIT)
		    {
		    	//cprintf("b4 fault_va >= KERNEL_BASE\n");
		        env_exit();

		    }

		    //cprintf("b4 pt_get_page_permissions\n");
		    //first case unmarked user heap page
		    int el_permissions =pt_get_page_permissions(faulted_env->env_page_directory, fault_va);
		    if((fault_va >=USER_HEAP_START&&fault_va<USER_HEAP_MAX) &&!(el_permissions& PERM_UHPAGE)){
		    		//cprintf("b4 PERM_UHPAGE\n");
					env_exit();

		    }
			//third case  wrong access rights(ya3ny read-only permissions)
			if((el_permissions & PERM_PRESENT) && !(el_permissions&PERM_WRITEABLE)){
				//cprintf("b4 PERM_WRITEABLE\n");
				env_exit();

			}


			/*============================================================================================*/
		}

		/*2022: Check if fault due to Access Rights */
		int perms = pt_get_page_permissions(faulted_env->env_page_directory, fault_va);
		if (perms & PERM_PRESENT)
			panic("Page @va=%x is exist! page fault due to violation of ACCESS RIGHTS\n", fault_va) ;
		/*============================================================================================*/

		// we have normal page fault =============================================================
		faulted_env->pageFaultsCounter ++ ;

//		cprintf("[%08s] user PAGE fault va %08x\n", faulted_env->prog_name, fault_va);
//		cprintf("\nPage working set BEFORE fault handler...\n");
//		env_page_ws_print(faulted_env);
		//int ffb = sys_calculate_free_frames();

		if(isBufferingEnabled())
		{
			__page_fault_handler_with_buffering(faulted_env, fault_va);
		}
		else
		{
			page_fault_handler(faulted_env, fault_va);
		}

		//2026: IF SUCCESSFULLY HANDLE THE FAULT, RESET THE REPETITION VALUE (Bug is handled el7 :))
		//To avoid considering 3 successive SUCCESSFUL faults on same page as an error
		{
			num_repeated_fault = 0;
			last_eip = 0;
			before_last_eip = 0;
			last_fault_va = 0;
			before_last_fault_va = 0;
		}
//		cprintf("\nPage working set AFTER fault handler...\n");
//		env_page_ws_print(faulted_env);
		//		int ffa = sys_calculate_free_frames();
		//		cprintf("fault handling @%x: difference in free frames (after - before = %d)\n", fault_va, ffa - ffb);
	}

	/*************************************************************/
	//Refresh the TLB cache
	tlbflush();
	/*************************************************************/
}


//=========================
// [2] TABLE FAULT HANDLER:
//=========================
void table_fault_handler(struct Env * curenv, uint32 fault_va)
{
	//cprintf("table_fault_handler @%x\n", fault_va);
	//panic("table_fault_handler() is not implemented yet...!!");
	//Check if it's a stack page
	uint32* ptr_table;
#if USE_KHEAP
	{
		ptr_table = create_page_table(curenv->env_page_directory, (uint32)fault_va);
	}
#else
	{
		__static_cpt(curenv->env_page_directory, (uint32)fault_va, &ptr_table);
	}
#endif
}

//=========================
// [3] PAGE FAULT HANDLER:
//=========================
/* Calculate the number of page faults according th the OPTIMAL replacement strategy
 * Given:
 * 	1. Initial Working Set List (that the process started with)
 * 	2. Max Working Set Size
 * 	3. Page References List (contains the stream of referenced VAs till the process finished)
 *
 * 	IMPORTANT: This function SHOULD NOT change any of the given lists
 */
int get_optimal_num_faults(struct WS_List *initWorkingSet, int maxWSSize, struct PageRef_List *pageReferences)
{
	panic("get_optimal_num_faults() is not implemented yet...!!");
}

void page_fault_handler(struct Env * faulted_env, uint32 fault_va)
{
#if USE_KHEAP
	struct WorkingSetElement *victimWSElement = NULL;
	uint32 activeWSSize = LIST_SIZE(&(faulted_env->page_WS_active_list));
	uint32 secondWSSize = LIST_SIZE(&(faulted_env->page_WS_second_list));
#else
	int iWS =faulted_env->page_last_WS_index;
	uint32 activeWSSize = env_page_ws_get_size(faulted_env);
#endif
	if(activeWSSize + secondWSSize < (faulted_env->page_WS_max_size))
	{
		if(isPageReplacmentAlgorithmFIFO())
		{
			//TODO: [PROJECT'26.GM#3] FAULT HANDLER I - [12] Placement

//			cprintf("--- BEFORE FAULT (va = %x) ---\n", fault_va);
//			env_page_ws_print(faulted_env);

			//1-first we allocate the faulted_va in memory
			struct FrameInfo* ptr_frameinformation_tt=NULL;
			bool place_in_memory = 0;

			//cprintf("b4 allocate\n");
			allocate_frame(&ptr_frameinformation_tt);

            //cprintf("b4 map\n");
            map_frame(faulted_env->env_page_directory,ptr_frameinformation_tt,fault_va,PERM_PRESENT | PERM_WRITEABLE | PERM_USER);

			//we check if the faulted page isn't in the page file

			uint32 pag_stat_in_pf_tt = pf_read_env_page(faulted_env, (void*)fault_va);
            if (pag_stat_in_pf_tt == E_PAGE_NOT_EXIST_IN_PF){

            	//cprintf("b4 fault_va >= USTACKBOTTOM && fault_va < USTACKTOP)&&\n");

                if((fault_va >= USTACKBOTTOM && fault_va < USTACKTOP)||
                                 (fault_va>=USER_HEAP_START &&fault_va<USER_HEAP_MAX)){
                	//cprintf("Stack or heap\n");
                	place_in_memory=1;
                             }
             }
            else {//it is in mem-> pag_stat_in_pf_tt != E_PAGE_NOT_EXIST_IN_PF
           				place_in_memory = 1;
           			}

            if(place_in_memory){
            	//cprintf("b4 wse_tt\n");

            	//Add its address to the page working set list and add it to the list tail
				struct WorkingSetElement *wse_tt = env_page_ws_list_create_element(faulted_env,ROUNDDOWN(fault_va, PAGE_SIZE));

				//cprintf("b4 LIST_INSERT_TAIL\n");
				LIST_INSERT_TAIL(&(faulted_env->page_WS_active_list), wse_tt);
				uint32 ws_size = LIST_SIZE(&(faulted_env->page_WS_active_list));

				if (ws_size == faulted_env->page_WS_max_size)
				{
					faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_active_list));

				}
				else{
					faulted_env->page_last_WS_element = NULL;
				}
            }


            else if(place_in_memory==0){
            	unmap_frame(faulted_env->env_page_directory, fault_va);
            	env_exit();
            }

//			cprintf("--- AFTER FAULT (va = %x) ---\n", fault_va);
//			env_page_ws_print(faulted_env);





		}
		else if(isPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX))
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [2] LRU Placement

			uint32 activemax = faulted_env->page_WS_max_size - faulted_env->page_2nd_WS_size;
			struct WorkingSetElement *ws_tt;
			LIST_FOREACH(ws_tt, &(faulted_env->page_WS_second_list),WorkingSetElement)
				if (ROUNDDOWN(ws_tt->virtual_address, PAGE_SIZE) == ROUNDDOWN(fault_va, PAGE_SIZE)){
					break;
				}
			if(ws_tt==NULL){
				//first case if active list is full
				struct FrameInfo* ptr_frameinformation_tt = NULL;
				bool place_in_memory = 0;

				allocate_frame(&ptr_frameinformation_tt);
				map_frame(faulted_env->env_page_directory, ptr_frameinformation_tt, fault_va, PERM_PRESENT | PERM_WRITEABLE | PERM_USER);

				uint32 pag_stat_in_pf_tt = pf_read_env_page(faulted_env, (void*)fault_va);
				if (pag_stat_in_pf_tt == E_PAGE_NOT_EXIST_IN_PF)
				{
					if ((fault_va >= USTACKBOTTOM && fault_va < USTACKTOP) ||
								(fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX))
						place_in_memory = 1;
				}
				else
				{
					place_in_memory = 1;
				}
				if(place_in_memory){
					if (LIST_SIZE(&(faulted_env->page_WS_active_list)) >= activemax){
						struct WorkingSetElement *vic = LIST_LAST(&(faulted_env->page_WS_active_list));
						LIST_REMOVE(&(faulted_env->page_WS_active_list),vic);
						pt_set_page_permissions(faulted_env->env_page_directory, vic->virtual_address, 0, PERM_PRESENT);
						LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), vic);

					}
					 struct WorkingSetElement *wse_tt =
					 env_page_ws_list_create_element(faulted_env, ROUNDDOWN(fault_va, PAGE_SIZE));
					 LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), wse_tt);
				}
				else if(place_in_memory==0){
					unmap_frame(faulted_env->env_page_directory, fault_va);
					env_exit();
				}

			}
			else{
				//2. If the faulted page in the 2nd list, move it to the active list & handle the overflow
				LIST_REMOVE(&(faulted_env->page_WS_second_list), ws_tt);
				pt_set_page_permissions(faulted_env->env_page_directory,ROUNDDOWN(fault_va, PAGE_SIZE), PERM_PRESENT, 0);
				LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), ws_tt);
				if (LIST_SIZE(&(faulted_env->page_WS_active_list)) > activemax){
						struct WorkingSetElement *vic = LIST_LAST(&(faulted_env->page_WS_active_list));
						LIST_REMOVE(&(faulted_env->page_WS_active_list),vic);
						pt_set_page_permissions(faulted_env->env_page_directory, vic->virtual_address, 0, PERM_PRESENT);
						LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), vic);

					}
			}




		}
	}
	else
	{
		if (isPageReplacmentAlgorithmFIFO())
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [1] FIFO Replacement
			//Your code is here
			//Comment the following line
			//faulted_env->page_last_WS_element = (struct WorkingSetElement *)LIST_FIRST(&(faulted_env->page_WS_active_list));


			struct WorkingSetElement *head= faulted_env->page_WS_active_list.lh_first;
			uint32 victim_va = head->virtual_address;
			//we check it the page is modified
			int perms = pt_get_page_permissions(faulted_env->env_page_directory, victim_va);
			//if modified we have to update the page in the page file
			if (perms & PERM_MODIFIED){
				uint32 *ptr_ptable_tt = NULL;
				struct FrameInfo *ptr_f_info_tt = get_frame_info(faulted_env->env_page_directory,victim_va,&ptr_ptable_tt);

				pf_update_env_page(faulted_env, victim_va, ptr_f_info_tt);
			}
			//then we unmap the victim
			unmap_frame(faulted_env->env_page_directory, victim_va);
			//remove it from ws
			LIST_REMOVE(&(faulted_env->page_WS_active_list), head);

			//placement for the faulted_va
			struct FrameInfo* ptr_frameinformation_tt=NULL;
			bool place_in_memory = 0;

			//cprintf("b4 allocate\n");
			allocate_frame(&ptr_frameinformation_tt);

			//cprintf("b4 map\n");
			map_frame(faulted_env->env_page_directory,ptr_frameinformation_tt,fault_va,PERM_PRESENT | PERM_WRITEABLE | PERM_USER);

			//we check if the faulted page isn't in the page file


			uint32 pag_stat_in_pf_tt = pf_read_env_page(faulted_env, (void*)fault_va);
			if (pag_stat_in_pf_tt == E_PAGE_NOT_EXIST_IN_PF){

				//cprintf("b4 fault_va >= USTACKBOTTOM && fault_va < USTACKTOP)&&\n");

				if((fault_va >= USTACKBOTTOM && fault_va < USTACKTOP)||
								 (fault_va>=USER_HEAP_START &&fault_va<USER_HEAP_MAX)){
					//cprintf("Stack or heap\n");
					place_in_memory=1;
							 }
			 }
			else {
					//it is in mem-> pag_stat_in_pf_tt != E_PAGE_NOT_EXIST_IN_PF
					place_in_memory = 1;
				}

			if(place_in_memory){
				//cprintf("b4 wse_tt\n");

				//Add its address to the page working set list and add it to the list tail
				struct WorkingSetElement *wse_tt = env_page_ws_list_create_element(faulted_env,ROUNDDOWN(fault_va, PAGE_SIZE));

				//cprintf("b4 LIST_INSERT_TAIL\n");
				LIST_INSERT_TAIL(&(faulted_env->page_WS_active_list), wse_tt);
				uint32 ws_size = LIST_SIZE(&(faulted_env->page_WS_active_list));

				if (ws_size == faulted_env->page_WS_max_size)
				{
					faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_active_list));

				}
				else{
					faulted_env->page_last_WS_element = NULL;
				}
			}


			else if(place_in_memory==0){
				unmap_frame(faulted_env->env_page_directory, fault_va);
				env_exit();
			}

			//			cprintf("--- AFTER FAULT (va = %x) ---\n", fault_va);
			//			env_page_ws_print(faulted_env);





		}
		else if (isPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX))
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [3] LRU Replacement
			//Your code is here

			uint32 activemax = faulted_env->page_WS_max_size - faulted_env->page_2nd_WS_size;

			//we check first if the faulted_va is in the 2nd list or not (to avoid repeating the va)
			struct WorkingSetElement *ws_tt;
			LIST_FOREACH(ws_tt, &(faulted_env->page_WS_second_list), WorkingSetElement)
				if (ROUNDDOWN(ws_tt->virtual_address, PAGE_SIZE) == ROUNDDOWN(fault_va, PAGE_SIZE)) break;

			if (ws_tt != NULL)
			{
				//it is in the 2nd list so we place it in the active list and take the last va in the active list and put it in 2nd list
				LIST_REMOVE(&(faulted_env->page_WS_second_list), ws_tt);
				pt_set_page_permissions(faulted_env->env_page_directory, ROUNDDOWN(fault_va, PAGE_SIZE), PERM_PRESENT, 0);
				LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), ws_tt);

				if (LIST_SIZE(&(faulted_env->page_WS_active_list)) > activemax)
				{
					struct WorkingSetElement *vic = LIST_LAST(&(faulted_env->page_WS_active_list));
					LIST_REMOVE(&(faulted_env->page_WS_active_list), vic);
					pt_set_page_permissions(faulted_env->env_page_directory, vic->virtual_address, 0, PERM_PRESENT);
					LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), vic);
				}
			}
			else
			{
				//we check if it's a valid adr or not first like we did in placement
				struct FrameInfo* ptr_frameinformation_tt = NULL;
				bool place_in_memory = 0;

				allocate_frame(&ptr_frameinformation_tt);
				map_frame(faulted_env->env_page_directory, ptr_frameinformation_tt, fault_va, PERM_PRESENT | PERM_WRITEABLE | PERM_USER);

				pt_set_page_permissions(faulted_env->env_page_directory,
													ROUNDDOWN(fault_va, PAGE_SIZE), 0, PERM_MODIFIED);
				uint32 pag_stat_in_pf_tt = pf_read_env_page(faulted_env, (void*)fault_va);
				if (pag_stat_in_pf_tt == E_PAGE_NOT_EXIST_IN_PF)
				{
					if ((fault_va >= USTACKBOTTOM && fault_va < USTACKTOP) ||
								(fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX))
						place_in_memory = 1;
				}
				else
				{
					place_in_memory = 1;
				}
				if(place_in_memory==0){
					unmap_frame(faulted_env->env_page_directory, fault_va);
					env_exit();
				}
				else
				{
					//Replacement
					//we remove the last element from 2nd list
					if ((LIST_SIZE(&(faulted_env->page_WS_active_list)) >= activemax)
								&& (LIST_SIZE(&(faulted_env->page_WS_second_list)) >= faulted_env->page_2nd_WS_size))
					{
						struct WorkingSetElement *sec_list_victim=  LIST_LAST(&(faulted_env->page_WS_second_list));
						//we check if it's modified or not b4 unmap
						int el_permissions=pt_get_page_permissions(faulted_env->env_page_directory,sec_list_victim->virtual_address);

						if ( el_permissions& PERM_MODIFIED)
						{

							uint32 *ptr_ptable_tt = NULL;
							struct FrameInfo *ptr_f_info_tt = get_frame_info(faulted_env->env_page_directory, sec_list_victim->virtual_address, &ptr_ptable_tt);
							pf_update_env_page(faulted_env, sec_list_victim->virtual_address, ptr_f_info_tt);
						}
						unmap_frame(faulted_env->env_page_directory, sec_list_victim->virtual_address);
						LIST_REMOVE(&(faulted_env->page_WS_second_list), sec_list_victim);
					}

					//overflow
					if (LIST_SIZE(&(faulted_env->page_WS_active_list)) >= activemax)
					{
						struct WorkingSetElement *active_list_victim = LIST_LAST(&(faulted_env->page_WS_active_list));
						LIST_REMOVE(&(faulted_env->page_WS_active_list), active_list_victim);
						pt_set_page_permissions(faulted_env->env_page_directory, active_list_victim->virtual_address, 0, PERM_PRESENT);
						LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), active_list_victim);
					}

					//we place the new faulted_va in head of active list
					struct WorkingSetElement *wse =
						env_page_ws_list_create_element(faulted_env, ROUNDDOWN(fault_va, PAGE_SIZE));
					LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), wse);
				}
			}

	}
}

}

void __page_fault_handler_with_buffering(struct Env * curenv, uint32 fault_va)
{
	panic("this function is not required...!!");
}

