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

1. The code has been read, understood, and tested for the provided examples.
2. The code was compiled using homebrew LLVM using the above command
3. The graphical view of the MemorySSA graph is created using the `dot` program.
For `3`, the graphical view of the MemorySSA graph is created using the `dot` program.

To create it, a `MemorySSA.dot` file was created to 