# FOS — Operating Systems Project (OS’26-27)

Extending the **FOS** educational operating system with memory management, fault handling, CPU scheduling, synchronization, and inter-process communication.

## Team Members

| Name | GitHub | Individual Module |
|---|---|---|
| Mariam Ghanem | [@yurachhii](https://github.com/yurachhii) | IPC #1 |
| Haneen Afifi | [@haneen35](https://github.com/haneen35) | CPU Scheduling |
| Hannah | [@Hannahcide](https://github.com/Hannahcide) | IPC #2 |
| Malak Hussien | [@malakh11037](https://github.com/malakh11037) | Fault Handler II (Replacement) |
| Manar Eid | [@manarreid](https://github.com/manarreid) | User Heap |
| Donia Gamal | [@UnknownUser7717](https://github.com/UnknownUser7717) | Shared Memory |

## Project Structure

```
.
├── inc/    # Shared headers and definitions
├── kern/   # Kernel source (memory, traps, scheduler, concurrency, IPC)
└── lib/    # User-side libraries (dynamic allocator, user heap, IPC)
```

## Group Modules

### 1. Dynamic Allocator (Buddy System) — `lib/dynamic_allocator.c`
Fast, memory-efficient allocation of small blocks.
- [x] `get_block_size`
- [x] `alloc_block` (splits blocks into buddies)
- [x] `free_block` (merges free buddies)

### 2. Kernel Heap — `kern/mem/kheap.c`
Block allocator for small sizes, page allocator (**Custom Fit**) for large ones.
- [x] `create_buddy_space`, `delete_buddy_space`
- [x] `kmalloc`, `kfree`
- [x] `kheap_physical_address`, `kheap_virtual_address`

### 3. Fault Handler I (Placement) — `kern/trap/fault_handler.c`
- [x] User kernel stack creation with a guard page (`create_user_kern_stack`)
- [x] Invalid pointer checks (`fault_handler`)
- [x] Page placement (`page_fault_handler`)

### 4. Blocking — `kern/conc/`
- [x] `sleep`, `wakeup_one`, `wakeup_all`
- [x] `acquire_sleeplock`, `release_sleeplock`

## Individual Modules

### M1. Fault Handler II (Replacement) — `kern/trap/fault_handler.c`
- [x] FIFO replacement
- [x] LRU (lists approximation) placement
- [x] LRU (lists approximation) replacement

### M2. User Heap — `lib/uheap.c`, `kern/mem/chunk_operations.c`
Lazy allocation: pages are brought into memory only when accessed.
- [x] `create_buddy_space`, `delete_buddy_space`
- [x] `malloc` (Custom Fit), `free`
- [x] `allocate_user_mem`, `free_user_mem`

### M3. CPU Scheduling (MLFQ) — `kern/cpu/`
Multi-level feedback queue with starvation prevention.
- [x] `sched_set_starv_thresh`
- [x] `sched_init_MLFQ`
- [x] `fos_scheduler_MLFQ`
- [x] `clock_interrupt_handler`

### M4. IPC #1 (Private Mailbox) — `lib/ipc.c`, `kern/ipc/ipc.c`
One-to-one and many-to-one messaging.
- [x] `ipc_create_data_message`, `ipc_send`, `ipc_receive`
- [x] `ipc_create_env_mailbox`, `ipc_delete_env_mailbox`
- [x] `sys_ipc_send`, `sys_ipc_receive`

### M5. IPC #2 (Public Mailbox) — `lib/ipc.c`, `kern/ipc/ipc.c`
One-to-many and many-to-many messaging.
- [x] `ipc_broadcast`, `sys_ipc_broadcast`
- [x] `sys_ipc_create_mailbox`, `sys_ipc_delete_mailbox`
- [x] `sys_ipc_connect`, `sys_ipc_disconnect`
- [x] `ipc_get_mailbox`

### M6. Shared Memory — `lib/uheap.c`, `kern/mem/shared_memory_manager.c`
- [x] `smalloc`, `sget`
- [x] `alloc_share`, `get_share_info`
- [x] `create_shared_object`, `get_shared_object`

## Useful FOS Commands

| Command | Description |
|---|---|
| `run <prog> <WS_size> [<2nd_WS_size>]` | Load and run a program |
| `load <prog> <WS_size> [<2nd_WS_size>]` | Load a program |
| `runall` | Run all loaded programs |
| `printall` | Print all programs |
| `fifo` | Use FIFO page replacement |
| `lru 2` | Use LRU lists approximation |
| `schedRR <quantum>` | Use Round Robin scheduling |
| `schedMLFQ <levels> <q1> ... <qN> <starvThresh>` | Use MLFQ scheduling |
| `sched?` | Show the current scheduler |
| `setStarvThr <threshold>` | Set the starvation threshold |

## Notes
- The kernel heap is enabled by setting `USE_KHEAP` to `1` in `inc/memlayout.h`.
- Shared kernel data is protected with locks.
