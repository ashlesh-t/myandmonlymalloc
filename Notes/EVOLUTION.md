
# Evolution of MyAndOnlyMalloc

This document explains how the allocator evolved.

---

# Phase 1 — Chunk List Allocator

Initial Design:

```

Allocator
├── allocated[]  (Chunk array)
├── freed[]      (Chunk array)
├── temp[]       (Chunk array)
└── heap buffer

```

Each chunk:

```

typedef struct {
void *start;
size_t size;
} Chunk;

```

### Allocation Strategy

- Linear search in freed[]
- Remove chunk
- Split manually
- Insert into allocated[]
- Merge using temp buffer

### Problems

❌ O(n) search  
❌ O(n) insert (sorting required)  
❌ Fragmentation grows quickly  
❌ Hard limit on chunk capacity  
❌ No metadata inside blocks  
❌ Poor scaling  

This was educational — but not production-grade.

---

#  Phase 2 —  Model Shift

I changed the thinking from:

> "Track memory externally using arrays"

to

> "Memory should describe itself"

This is when we introduced:

BlockHeader inside the memory itself.

---

#  Phase 3 — Arena + Bins Design

New Architecture:

```

Allocator
└── Arena
├── memory
├── total_size
└── bins[NUM_BINS]

```

Memory now looks like:

```

[Header][Data][Header][Data][Header][Data]

```

Each free block is linked:

```

BlockHeader {
size
next
free flag
}

```

Bins are segregated:

```

bins[0] → small blocks
bins[1] → medium
bins[2] → large
...

```

---

#  What Changed Conceptually?

Old:

```

Metadata outside memory
Manual chunk tracking
Global arrays
Sorting required

```

New:

```

Metadata inside memory
Self-describing blocks
Linked free lists
O(1) insertion
Better locality

```

---

#  Complexity Comparison

| Feature              | Chunk Allocator | Arena/Bins |
|----------------------|----------------|------------|
| Allocation Search    | O(n)           | Better     |
| Free Insert          | O(n)           | O(1)       |
| Fragmentation Control| Weak           | Stronger   |
| Scalability          | Limited        | Expandable |

---

# The Big Realization

Memory allocators should:

1. Store metadata inside memory
2. Avoid global sorted arrays
3. Use segregated bins
4. Be page-backed
5. Support splitting and coalescing


# Where We Are Now

✔ Arena-based  
✔ Segregated bins  
✔ Block splitting  
✔ Page-backed memory  
✔ No malloc usage  
