# Dead Store Elimination

## Instructions

1. Read and understand the MemorySSADemo.cpp code and try it on some examples.
2. Compile the code -- e.g., on MacOS

```bash
$ clang++ -std=c++17 -fPIC \
    -shared MemorySSADemo.cpp -o libMemorySSADemo.dylib \
    $(llvm-config --cxxflags --ldflags) -lLLVM 
```

Compile the test examples to LLVM IR -- for example:

```bash
$ clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm test/demo2.c -o test/demo2.ll
$ opt -passes=mem2reg test/demo2.ll -S -o test/demo2_simplified.ll
```

3. Extend the MemorySSADemo.cpp code to produce a graphical view of the MemorySSA graph.
4. Implement a intraprocedural dead store elimination (DSE) pass following the logic of the pseudocode given in class. 
5. Make up a good test set for DSE.

## Solutions

### 1. Read and understand the MemorySSADemo.cpp
The code has been read, understood, and tested for the provided examples.

### 2. Compile the code
The code was compiled using homebrew LLVM using the commands provided by the instructions.

### 3. Produce a graphical view of the MemorySSA graph
The graphical view of the MemorySSA graph is created using the `dot` program.

The `MemorySSADemo.cpp` library was updated to be able to produce a `MemorySSA.dot` file which contains the graphical view of the MemorySSA graph. This is done by adding a new function called `generateDotFile` which generated the previously explained file. To use it, we do the following:

```bash
opt -load-pass-plugin=./libMemorySSADemo.dylib \
    -passes=memssa-demo \
    -disable-output \
    test/demo2_simplified.ll
```

Where the `test/demo2_simplified.ll` file is created using the previous instruction (from step 1), alongside the `libMemorySSADemo.dylib`

Once the `MemorySSA.dot` file has been created using the previous command, we can generate the visual graph by doing:
```bash
dot -Tpdf -o MemorySSA.pdf MemorySSA.dot
```

The complete pipeline to generating the pdf file for the graphical view of the MemorySSA graph is as follows:
```bash
$ clang++ -std=c++17 -fPIC \
    -shared MemorySSADemo.cpp -o libMemorySSADemo.dylib \
    $(llvm-config --cxxflags --ldflags) -lLLVM 
$ clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm test/demo2.c -o test/demo2.ll
$ opt -passes=mem2reg test/demo2.ll -S -o test/demo2_simplified.ll
$ opt -load-pass-plugin=./libMemorySSADemo.dylib \
    -passes=memssa-demo \
    -disable-output \
    test/demo2_simplified.ll
$ dot -Tpdf -o MemorySSA.pdf MemorySSA.dot
```

### 4. Dead Store Elimination

The Dead Store Elimination pass identifies and removes redundant store instructions that write to memory locations that are overwritten before being read.

#### Algorithm Overview

The DSE pass follows this logic:
1. For each store instruction in the function:
   - Find its clobbering memory access (the most recent write to the same/overlapping location)
   - If the clobber is another store that:
     - Must alias with the current store (writes to exact same location)
     - Has no intervening load between the two stores
   - Then the earlier store is dead and can be eliminated

#### Compilation

Compile the DSE pass library:

```bash
clang++ -std=c++17 -fPIC \
    -shared DeadStoreElimination.cpp -o libDeadStoreElim.dylib \
    $(llvm-config --cxxflags --ldflags) -lLLVM
```

#### Usage

To run the DSE pass on a test file:

```bash
# 1. Compile C source to LLVM IR
clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm test/dse_test.c -o test/dse_test.ll

# 2. Apply mem2reg to promote allocas to registers
opt -passes=mem2reg test/dse_test.ll -S -o test/dse_test_simplified.ll

# 3. Run the DSE pass
opt -load-pass-plugin=./libDeadStoreElim.dylib \
    -passes=dead-store-elim \
    test/dse_test_simplified.ll -S -o test/dse_test_optimized.ll
```

#### Complete Pipeline

Here's the complete workflow from C source to optimized IR:

```bash
# Compile the DSE pass
$ clang++ -std=c++17 -fPIC \
    -shared DeadStoreElimination.cpp -o libDeadStoreElim.dylib \
    $(llvm-config --cxxflags --ldflags) -lLLVM

# Compile test to IR
$ clang -O0 -Xclang -disable-O0-optnone -S -emit-llvm test/dse_simple.c -o test/dse_simple.ll

# Run DSE pass
$ opt -load-pass-plugin=./libDeadStoreElim.dylib \
    -passes=dead-store-elim \
    test/dse_simple.ll -S -o test/dse_simple_optimized.ll
```

Previously, for the DSE pass I was also doing a `mem2reg` pass, but this was optimizing dead code away, not allowing the dead store elimination to be showcased. So, for the case of our examples, we will not be simplifying the llvm IR with mem2reg.

#### Viewing Results

To see what the pass did:

1. **View the debug output** (printed to stderr during optimization):
   ```bash
   opt -load-pass-plugin=./libDeadStoreElim.dylib \
       -passes=dead-store-elim \
       test/dse_simple.ll -S -o test/dse_simple_optimized.ll
   ```

2. **Compare IR before and after**:
   ```bash
   diff test/dse_simple.ll test/dse_simple_optimized.ll
   ```

3. **Visualize MemorySSA before optimization** (optional):
   ```bash
   opt -load-pass-plugin=./libMemorySSADemo.dylib \
       -passes=memssa-demo \
       -disable-output \
       test/dse_test.ll
   dot -Tpdf -o MemorySSA_before.pdf MemorySSA.dot
   ```

#### Understanding the Output

The DSE pass produces detailed output:

```
=== Running Dead Store Elimination on function: test_func ===

Analyzing BasicBlock: entry
  Checking store:   store i32 10, ptr %x, align 4
    Clobbering access: LiveOnEntry
    ✗ Cannot eliminate: clobber is not a MemoryDef

  Checking store:   store i32 20, ptr %x, align 4
    Clobbering access: 1 = MemoryDef(liveOnEntry)
    Earlier store found:   store i32 10, ptr %x, align 4
    Alias result: MustAlias
    Has intervening load: No
    ✓ Marking earlier store as DEAD

=== Eliminating 1 dead store(s) ===
Removing: store i32 10, ptr %x, align 4
=== Dead Store Elimination Complete ===
```

### 5. Testing DSE

A total of 5 test cases was created

#### Example Test Cases

##### Test 1: Simple Dead Store
```c
// test/dse_simple.c
void simple_dead_store() {
    int x;
    x = 10;  // Dead - immediately overwritten
    x = 20;  // Live
}
```

##### Test 2: Dead Store with Intervening Load
```c
// test/dse_with_load.c
void dead_store_with_load() {
    int x, y;
    x = 10;  // Live - read before next write
    y = x;   // Load from x
    x = 20;  // Live
}
```

##### Test 3: Multiple Dead Stores
```c
// test/dse_multiple.c
void multiple_dead_stores() {
    int x;
    x = 1;   // Dead
    x = 2;   // Dead
    x = 3;   // Live
}
```

##### Test 4: Array Dead Store
```c
// test/dse_array.c
void array_dead_store() {
    int arr[10];
    arr[0] = 5;  // Dead - immediately overwritten
    arr[0] = 10; // Live
}
```

##### Test 5: Conditional Dead Store (False Positive Test)
```c
// test/dse_conditional.c
void conditional_store(int cond) {
    int x;
    x = 10;  // May be live if cond is true
    if (cond) {
        return;
    }
    x = 20;  // Live
}
```
