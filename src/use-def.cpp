//===- Hello.cpp - Example code from "Writing an LLVM Pass" ---------------===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//
//
// This file implements two versions of the LLVM "Hello World" pass described
// in docs/WritingAnLLVMPass.html
//
//===----------------------------------------------------------------------===//

#include <cassert>
#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/Bitcode/BitcodeWriter.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Pass.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/ToolOutputFile.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Transforms/Scalar.h>
#include <llvm/Transforms/Utils.h>
#include <set>

using namespace llvm;
static ManagedStatic<LLVMContext> GlobalContext;
static LLVMContext &getGlobalContext() { return *GlobalContext; }
/* In LLVM 5.0, when  -O0 passed to clang , the functions generated with clang
 * will have optnone attribute which would lead to some transform passes
 * disabled, like mem2reg.
 */
struct EnableFunctionOptPass : public FunctionPass {
  static char ID;
  EnableFunctionOptPass() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override {
    if (F.hasFnAttribute(Attribute::OptimizeNone)) {
      F.removeFnAttr(Attribute::OptimizeNone);
    }
    return true;
  }
};

char EnableFunctionOptPass::ID = 0;

///!TODO TO BE COMPLETED BY YOU FOR ASSIGNMENT 2
/// Updated 11/10/2017 by fargo: make all functions
/// processed by mem2reg before this pass.
struct FuncPtrPass : public ModulePass {
  static char ID; // Pass identification, replacement for typeid
  FuncPtrPass() : ModulePass(ID) {}

  // 待分析IR汇编程序中一个call指令的所有可能的被调用函数，每分析完一个call inst清空
  std::set<StringRef> call_list;
  std::set<Value *> _call_list;

  // <loc, callee> loc: call instruction, callee: called function
  std::map<unsigned, std::set<StringRef>> insts_call_lists;
  std::map<unsigned, std::set<Value *>> _insts_call_lists;

  // show the result
  void display_call_list(unsigned line) {
    errs() << line << " : ";
    auto it = this->call_list.begin();
    auto ie = this->call_list.end();
    if (it != ie) {
      errs() << *it;
      ++it;
    }
    for (; it != ie; ++it) {
      errs() << ", " << *it;
    }
    errs() << "\n";
  }

  void getDirectFuncptr(Function *callee) {
    call_list.insert(callee->getName());
    _call_list.insert(callee);
  };

  void getArgFuncptr(Argument *argument) {
    unsigned offset = argument->getArgNo();
    // get its parent caller to get the Actual function pointer parameter
    Function *parent_function = argument->getParent();
    for (User *U : parent_function->users()) {
      if (CallInst *call_inst = dyn_cast<CallInst>(U)) {
        Value *funcptr = call_inst->getArgOperand(offset);
        if (Function *func = dyn_cast<Function>(funcptr)) {
          getDirectFuncptr(func);
        } else if (Argument *argument = dyn_cast<Argument>(funcptr)) {
          getArgFuncptr(argument);
        } else if (PHINode *phi_node = dyn_cast<PHINode>(funcptr)) {
          getPhiNodeFuncptr(phi_node);
        } else if (CallInst *call_inst = dyn_cast<CallInst>(funcptr)) {
          // the function pointer is a call intruction return value,
          // recursively process
          getCallreturnFuncptr(call_inst);
        }
      }
    }
  };

  void getPhiNodeFuncptr(PHINode *phi_node) {
    for (Value *incoming : phi_node->incoming_values()) {
      if (Function *func = dyn_cast<Function>(incoming)) {
        getDirectFuncptr(func);
      } else if (Argument *argument = dyn_cast<Argument>(incoming)) {
        getArgFuncptr(argument);
      } else if (PHINode *phi_node = dyn_cast<PHINode>(incoming)) {
        getPhiNodeFuncptr(phi_node);
      } else if (CallInst *call_inst = dyn_cast<CallInst>(incoming)) {
        // the function pointer is a call intruction return value,
        // recursively process
        getCallreturnFuncptr(call_inst);
      }
    }
  };

  void getCallreturnFuncptr(CallInst *callinst){
    // TODO
  };

  void getDirectCallee(CallInst *callinst) {
    Function *callee = callinst->getCalledFunction();
    assert(callee != NULL);
    getDirectFuncptr(callee);
  }

  void getIndirectCallee(CallInst *callinst) {
    Value *funcptr = callinst->getCalledValue();
    if (Argument *argument = dyn_cast<Argument>(funcptr)) {
      getArgFuncptr(argument);
    } else if (PHINode *phi_node = dyn_cast<PHINode>(funcptr)) {
      getPhiNodeFuncptr(phi_node);
    } else if (CallInst *call_inst = dyn_cast<CallInst>(funcptr)) {
      // the function pointer is a call intruction,recursively process
      getCallreturnFuncptr(call_inst);
    }
  };

  bool runOnModule(Module &M) override {
    for (Module::iterator func = M.begin(); func != M.end(); func++) {
      for (Function::iterator bb = func->begin(); bb != func->end(); bb++) {
        for (BasicBlock::iterator inst = bb->begin(); inst != bb->end(); inst++) {
          if (CallInst *call = dyn_cast<CallInst>(inst)) {
            Function *callee = call->getCalledFunction();
            if (callee == NULL) {
              getIndirectCallee(call);
            } else if (callee->isIntrinsic()) {
              continue;
            } else {
              assert(isa<Function>(callee));
              getDirectCallee(call);
            }
            // 将调用记录存入insts_call_lists和_insts_call_lists
            // 展示结果
            unsigned line = call->getDebugLoc().getLine();
            this->insts_call_lists[line] = this->call_list;
            this->_insts_call_lists[line] = this->_call_list;
            display_call_list(line);
            this->call_list.clear();
            this->_call_list.clear();
          }
        }
      }
    }
    // analysis finished，no modification, return false
    return false;
  };
};

char FuncPtrPass::ID = 0;
static RegisterPass<FuncPtrPass> X("funcptrpass", "Print function call instruction");

static cl::opt<std::string> InputFilename(cl::Positional, cl::desc("<filename>.bc"), cl::init(""));

int main(int argc, char **argv) {
  LLVMContext &Context = getGlobalContext();
  SMDiagnostic Err;
  // Parse the command line to read the Inputfilename
  cl::ParseCommandLineOptions(argc, argv, "FuncPtrPass \n My first LLVM too which does not do much.\n");

  // Load the input module
  std::unique_ptr<Module> M = parseIRFile(InputFilename, Err, Context);
  if (!M) {
    Err.print(argv[0], errs());
    return 1;
  }

  llvm::legacy::PassManager Passes;

  /// Remove functions' optnone attribute in LLVM5.0
  Passes.add(new EnableFunctionOptPass());
  /// Transform it to SSA
  Passes.add(llvm::createPromoteMemoryToRegisterPass());

  /// Your pass to print Function and Call Instructions
  Passes.add(new FuncPtrPass());
  Passes.run(*M.get());
}
