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

