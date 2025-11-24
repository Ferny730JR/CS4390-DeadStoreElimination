#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/MemorySSA.h"
#include "llvm/Analysis/MemorySSAUpdater.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

struct DeadStorePass : PassInfoMixin<DeadStorePass> {

  // Check if there's an intervening load between two stores
  bool hasInterveningLoad(StoreInst *EarlierStore, StoreInst *LaterStore,
                          AAResults &AA) {
    // If stores are in different basic blocks, conservatively return true
    if (EarlierStore->getParent() != LaterStore->getParent()) {
      return true;
    }

    // Iterate through instructions between the two stores
    for (auto It = EarlierStore->getIterator(); It != LaterStore->getIterator();
         ++It) {
      Instruction &I = *It;

      // Skip the earlier store itself
      if (&I == EarlierStore)
        continue;

      // Check if this is a load instruction
      if (auto *LI = dyn_cast<LoadInst>(&I)) {
        // Check if the load may alias with the earlier store's location
        if (AA.alias(MemoryLocation::get(EarlierStore),
                     MemoryLocation::get(LI)) != AliasResult::NoAlias) {
          return true;
        }
      }

      // Also check for calls that might read memory
      if (auto *CI = dyn_cast<CallInst>(&I)) {
        // If the call might read memory, conservatively assume it interferes
        if (!CI->doesNotAccessMemory() && !CI->onlyWritesMemory()) {
          return true;
        }
      }
    }
    return false;
  }

  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM) {
    errs() << "\n=== Running Dead Store Elimination on function: "
           << F.getName() << " ===\n\n";

    auto &MSSA = AM.getResult<MemorySSAAnalysis>(F).getMSSA();
    auto &AA = AM.getResult<AAManager>(F);

    // Track stores to remove
    SmallVector<StoreInst *, 16> DeadStores;
    // Track which stores we've already marked as dead to avoid duplicates
    SmallPtrSet<StoreInst *, 16> MarkedDead;

    // Iterate through all instructions in the function
    for (auto &BB : F) {
      errs() << "Analyzing BasicBlock: " << BB.getName() << "\n";

      for (auto &I : BB) {
        auto *LaterStore = dyn_cast<StoreInst>(&I);
        if (!LaterStore)
          continue;

        errs() << "  Checking store: " << *LaterStore << "\n";

        // Get the MemoryDef for this store
        auto *LaterDef =
            dyn_cast_or_null<MemoryDef>(MSSA.getMemoryAccess(LaterStore));
        if (!LaterDef) {
          errs() << "    No MemoryDef found, skipping\n";
          continue;
        }

        // Find the clobbering memory access (the most recent write to
        // same/overlapping location)
        auto *Clobber = MSSA.getWalker()->getClobberingMemoryAccess(LaterDef);

        errs() << "    Clobbering access: ";
        Clobber->print(errs());
        errs() << "\n";

        // Check if the clobber is a MemoryDef (i.e., another store)
        if (auto *EarlierDef = dyn_cast<MemoryDef>(Clobber)) {
          Instruction *EarlierInst = EarlierDef->getMemoryInst();

          // Check if the clobbering instruction is a store
          if (auto *EarlierStore = dyn_cast_or_null<StoreInst>(EarlierInst)) {
            errs() << "    Earlier store found: " << *EarlierStore << "\n";

            // Check if the two stores must alias (write to the same location)
            auto AliasResult = AA.alias(MemoryLocation::get(LaterStore),
                                        MemoryLocation::get(EarlierStore));

            errs() << "    Alias result: "
                   << (AliasResult == AliasResult::MustAlias  ? "MustAlias"
                       : AliasResult == AliasResult::MayAlias ? "MayAlias"
                       : AliasResult == AliasResult::PartialAlias
                           ? "PartialAlias"
                           : "NoAlias")
                   << "\n";

            if (AliasResult == AliasResult::MustAlias) {
              // Check if there's an intervening load
              bool hasLoad = hasInterveningLoad(EarlierStore, LaterStore, AA);
              errs() << "    Has intervening load: " << (hasLoad ? "Yes" : "No")
                     << "\n";

              if (!hasLoad && !MarkedDead.count(EarlierStore)) {
                errs() << "    ✓ Marking earlier store as DEAD\n";
                DeadStores.push_back(EarlierStore);
                MarkedDead.insert(EarlierStore);
              } else if (hasLoad) {
                errs() << "    ✗ Cannot eliminate: intervening load exists\n";
              } else {
                errs() << "    ✗ Already marked as dead\n";
              }
            }
          }
        }
        errs() << "\n";
      }
    }

    // If no dead stores found, return early
    if (DeadStores.empty()) {
      errs() << "=== No dead stores found ===\n\n";
      return PreservedAnalyses::all();
    }

    // Remove dead stores
    errs() << "=== Eliminating " << DeadStores.size() << " dead store(s) ===\n";
    MemorySSAUpdater Updater(&MSSA);

    for (StoreInst *SI : DeadStores) {
      errs() << "Removing: " << *SI << "\n";
      Updater.removeMemoryAccess(SI);
      SI->eraseFromParent();
    }

    errs() << "=== Dead Store Elimination Complete ===\n\n";

    // Mark all analyses as invalidated since we modified the IR
    return PreservedAnalyses::none();
  }
};

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "DeadStorePass", "v1.2",
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "dead-store-elim") {
                    FPM.addPass(DeadStorePass());
                    return true;
                  }
                  return false;
                });
          }};
}
