#include "llvm/Analysis/MemorySSA.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include <map>

using namespace llvm;

struct MemorySSADemoPass : PassInfoMixin<MemorySSADemoPass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM) {
    auto &MSSAResult = AM.getResult<MemorySSAAnalysis>(F);
    auto &MSSA = MSSAResult.getMSSA();

    errs() << "Analyzing function: " << F.getName() << "\n";

    // Iterate over basic blocks to show all MemoryAccesses
    for (auto &BB : F) {
      errs() << "BasicBlock: " << BB.getName() << "\n";

      // MemoryPhi nodes are found at block entries
      if (auto *Phi = MSSA.getMemoryAccess(&BB)) {
        if (auto *MPhi = dyn_cast<MemoryPhi>(Phi)) {
          errs() << "  MemoryPhi for block " << BB.getName() << ":\n";
          for (unsigned i = 0; i < MPhi->getNumIncomingValues(); ++i) {
            auto *IncomingAcc = MPhi->getIncomingValue(i);
            auto *Pred = MPhi->getIncomingBlock(i);
            errs() << "    from " << Pred->getName() << ": ";
            IncomingAcc->print(errs());
            errs() << "\n";
          }
        }
      }

      // Iterate over instructions for MemoryDef/Use
      for (auto &I : BB) {
        if (auto *MA = MSSA.getMemoryAccess(&I)) {
          errs() << "  ";
          MA->print(errs());
          errs() << "\n";
        }
      }
    }

    // Generate DOT file
    generateDotFile(F, MSSA);

    return PreservedAnalyses::all();
  }

private:
  void generateDotFile(Function &F, MemorySSA &MSSA) {
    std::error_code EC;
    raw_fd_ostream DotFile("MemorySSA.dot", EC);

    if (EC) {
      errs() << "Error opening MemorySSA.dot: " << EC.message() << "\n";
      return;
    }

    errs() << "Generating DOT file: MemorySSA.dot\n";

    // Map to store unique IDs for each MemoryAccess
    std::map<const MemoryAccess *, unsigned> AccessToID;
    unsigned NextID = 0;

    // Helper lambda to get or create ID for a MemoryAccess
    auto getID = [&](const MemoryAccess *MA) -> unsigned {
      if (AccessToID.find(MA) == AccessToID.end()) {
        AccessToID[MA] = NextID++;
      }
      return AccessToID[MA];
    };

    // Start DOT file
    DotFile << "digraph MemorySSA {\n";
    DotFile << "  rankdir=TB;\n";
    DotFile << "  node [shape=box, fontname=\"Courier\"];\n";
    DotFile << "  edge [fontname=\"Courier\", fontsize=10];\n\n";

    // Add a label for the graph
    DotFile << "  labelloc=\"t\";\n";
    DotFile << "  label=\"MemorySSA Graph for function: " << F.getName()
            << "\";\n\n";

    // First pass: Create all nodes
    for (auto &BB : F) {
      // Handle MemoryPhi nodes
      if (auto *MPhi = dyn_cast_or_null<MemoryPhi>(MSSA.getMemoryAccess(&BB))) {
        unsigned PhiID = getID(MPhi);
        DotFile << "  node" << PhiID << " [label=\"";
        DotFile << "MemoryPhi\\n";
        DotFile << "BB: " << BB.getName();
        DotFile << "\", style=filled, fillcolor=lightblue];\n";
      }

      // Handle MemoryDef and MemoryUse
      for (auto &I : BB) {
        if (auto *MA = MSSA.getMemoryAccess(&I)) {
          unsigned NodeID = getID(MA);

          DotFile << "  node" << NodeID << " [label=\"";

          if (auto *MDef = dyn_cast<MemoryDef>(MA)) {
            DotFile << "MemoryDef\\n";

            // Get the instruction string
            std::string InstStr;
            raw_string_ostream RSO(InstStr);
            I.print(RSO);
            RSO.flush();

            // Escape special characters and truncate if too long
            std::string EscapedInst = escapeLabel(InstStr);
            if (EscapedInst.length() > 60) {
              EscapedInst = EscapedInst.substr(0, 57) + "...";
            }
            DotFile << EscapedInst;

            DotFile << "\", style=filled, fillcolor=lightcoral];\n";

          } else if (auto *MUse = dyn_cast<MemoryUse>(MA)) {
            DotFile << "MemoryUse\\n";

            // Get the instruction string
            std::string InstStr;
            raw_string_ostream RSO(InstStr);
            I.print(RSO);
            RSO.flush();

            // Escape special characters and truncate if too long
            std::string EscapedInst = escapeLabel(InstStr);
            if (EscapedInst.length() > 60) {
              EscapedInst = EscapedInst.substr(0, 57) + "...";
            }
            DotFile << EscapedInst;

            DotFile << "\", style=filled, fillcolor=lightgreen];\n";
          }
        }
      }
    }

    // Handle LiveOnEntry node if it exists
    auto *LOE = MSSA.getLiveOnEntryDef();
    if (LOE) {
      unsigned LOEID = getID(LOE);
      DotFile << "  node" << LOEID
              << " [label=\"LiveOnEntry\", style=filled, fillcolor=gold];\n";
    }

    DotFile << "\n";

    // Second pass: Create all edges (def-use relationships)
    for (auto &BB : F) {
      // Handle MemoryPhi edges
      if (auto *MPhi = dyn_cast_or_null<MemoryPhi>(MSSA.getMemoryAccess(&BB))) {
        unsigned PhiID = getID(MPhi);

        for (unsigned i = 0; i < MPhi->getNumIncomingValues(); ++i) {
          auto *IncomingAcc = MPhi->getIncomingValue(i);
          auto *IncomingBB = MPhi->getIncomingBlock(i);
          unsigned IncomingID = getID(IncomingAcc);

          DotFile << "  node" << IncomingID << " -> node" << PhiID;
          DotFile << " [label=\"" << IncomingBB->getName() << "\"];\n";
        }
      }

      // Handle MemoryDef and MemoryUse edges
      for (auto &I : BB) {
        if (auto *MA = MSSA.getMemoryAccess(&I)) {
          unsigned NodeID = getID(MA);

          if (auto *MDef = dyn_cast<MemoryDef>(MA)) {
            // MemoryDef has a defining access
            auto *DefAcc = MDef->getDefiningAccess();
            unsigned DefID = getID(DefAcc);
            DotFile << "  node" << DefID << " -> node" << NodeID << ";\n";

          } else if (auto *MUse = dyn_cast<MemoryUse>(MA)) {
            // MemoryUse has a defining access
            auto *DefAcc = MUse->getDefiningAccess();
            unsigned DefID = getID(DefAcc);
            DotFile << "  node" << DefID << " -> node" << NodeID
                    << " [style=dashed];\n";
          }
        }
      }
    }

    DotFile << "}\n";
    DotFile.close();

    errs() << "DOT file generated successfully!\n";
    errs() << "Generate PDF with: dot -Tpdf MemorySSA.dot -o MemorySSA.pdf\n";
  }

  // Helper function to escape special characters in DOT labels
  std::string escapeLabel(const std::string &str) {
    std::string result;
    for (char c : str) {
      switch (c) {
      case '"':
        result += "\\\"";
        break;
      case '\\':
        result += "\\\\";
        break;
      case '\n':
        result += "\\n";
        break;
      case '\r':
        // Skip carriage returns
        break;
      default:
        result += c;
      }
    }
    return result;
  }
};

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "MemorySSADemoPass", "v0.9",
          [](PassBuilder &PB) {
            PB.registerAnalysisRegistrationCallback(
                [](FunctionAnalysisManager &FAM) {
                  FAM.registerPass([] { return MemorySSAAnalysis(); });
                });

            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "memssa-demo") {
                    FPM.addPass(MemorySSADemoPass());
                    return true;
                  }
                  return false;
                });
          }};
}
