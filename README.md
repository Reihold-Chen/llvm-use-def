# 识别对 bitcode 文件中的函数调用指令
- 目标：熟悉 LLVM 中间表示， use def 链
- 要求：打印被调用函数的名称和行号
- 函数指针：
  - 计算 出可能调用的函数 不考虑当函数指针被 Store 到 memory 中的情况

# 测试
./build/llvmassignment temp.bc

- 编译.bc 文件
clang -c -O0 -g3 -emit-llvm a.c -o a.bc 