We will implement anew things my be not\
- Linear Allocators
- Fixed Size Chunks Allocators #Todo Circular stretchable chnks ??

How to check which is an pointer in Heap??
  

befor ethis
Now lets make an makefile and run the thing 
1. gcc -g O0 -o myprog main
2. gdb ./myprog
3. file ./myprog
4. break main
5. run
6. n , p root , display root

Heap
1. correct ptr
2. invalid within allocated mmem
3. Invalid outside


doint just normal heapallow will lead to duplicate value but  printf("%p\n",malloc(0)); always unique in for loops