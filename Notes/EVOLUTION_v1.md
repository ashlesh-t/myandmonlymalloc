# EVOLUTION_v1: The "Compact Coalescer" Architecture

This document tracks the major architectural leap from a basic segregated-fit allocator to a high-performance, thread-safe, coalescing memory manager.

## 1. The Core Architectural Shift
The primary goal of this evolution was to eliminate **External Fragmentation** without sacrificing the $O(1)$ performance of the original binning strategy.

### Before vs. After
| Feature | Original (v0) | Compact Coalescer (v1) |
| :--- | :--- | :--- |
| **Metadata** | 24-byte Header (Size, Next, Free flag) | **8-byte** Header (Bit-packed Size/Flags) |
| **Coalescing** | None (Blocks stayed fragmented) | **Full $O(1)$** Forward & Backward Merging |
| **Bin List** | Singly Linked ($O(N)$ removal) | **Doubly Linked** ($O(1)$ removal) |
| **Alignment** | Hardcoded 8-byte | **Dynamic** 8 or 16-byte (Load-time) |
| **Large Alloc** | Bin-limited (Failed on large requests) | **Mmap Bypass** (Handles >128KB directly) |
| **Concurrency** | Thread-Unsafe | **Thread-Safe** (Atomic Mutex Locking) |

---

## 2. Key Innovations & Why They Matter

### A. Bit-Packed Metadata (The "Stealth" Header)
By utilizing the fact that allocations are 8-byte aligned, the lower 3 bits of the `size` field are always zero. We "stole" these bits to store:
*   **Bit 0 (IS_FREE):** Current block status.
*   **Bit 1 (PREV_FREE):** Status of the neighbor behind us in memory.
*   **Bit 2 (IS_MMAP):** Whether this block was mapped directly from the OS.

**Result:** Allocated blocks have only **8 bytes of overhead**. This is the absolute theoretical minimum for a 64-bit allocator, maximizing the memory available to the user.

### B. $O(1)$ Coalescing with Boundary Tags
To merge blocks in constant time without searching, we implemented **Boundary Tags**:
1.  **Forward:** Since we know our own size, we jump to `current + size` to see if the next neighbor is free.
2.  **Backward:** If `PREV_FREE` is set, we look at the 8 bytes *immediately before* our header. This "footer" contains the size of the previous block, allowing us to jump back instantly.

### C. Doubly-Linked Bin Removal
The biggest performance bottleneck in coalescing is removing a neighbor from its "size bin." 
*   In a **Singly-Linked List**, you must traverse the list ($O(N)$) to find the element pointing to your neighbor.
*   In our **Doubly-Linked List**, every block knows its `next` and `prev` in the bin. We can "pluck" a block out of a list in **constant time**, making `free()` incredibly fast despite the complex merging logic.

### D. Smart `realloc` (Expansion Logic)
Standard reallocators usually allocate new memory and copy data. Our **Smart Realloc** checks if the *next* block in memory is free and large enough to satisfy the growth request.
*   If possible, it absorbs the neighbor and returns the **same pointer**.
*   This avoids a `memcpy` and a second `malloc`, which is critical for performance in growing buffers (like a `vector` or `string` implementation).

### E. Safety Sentinels
To prevent "Wild Coalescing" (merging into memory not owned by the arena), we placed **Sentinel Blocks** at the exact start and end of the arena. These are marked as permanently "Allocated," acting as hard walls that naturally stop the coalescing logic.

---

## 3. Performance Metrics
*   **Allocation Speed:** $O(1)$ (First-fit in segregated bins).
*   **Free Speed:** $O(1)$ (Immediate coalescing + Doubly-linked removal).
*   **Space Efficiency:** ~98% for large arenas (Only 8-byte overhead per allocated chunk).

## 4. Integrity Verification
We implemented `arena_check()`, which performs a full heap traversal. It verifies:
1.  **Pointer Alignment:** Every user pointer satisfies the 8/16-byte requirement.
2.  **Flag Propagation:** The `PREV_FREE` bit of block $N$ matches the `IS_FREE` bit of block $N-1$.
3.  **Footer Symmetry:** Free block footers perfectly match their headers.
4.  **Heap Continuity:** The sum of all block sizes exactly equals the total arena size.

---
**Status:** Phase 1-5 Complete.
**Next Steps:** Implement Per-Thread Caching (TCACHE) to reduce lock contention.
