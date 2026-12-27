# Lab data: the LLVM-style toolchain. Rendered by tools/gen/gen_labs.py.


def T(suite, filter=None, **knobs):
    t = {"suite": suite}
    if filter:
        t["filter"] = filter
    if knobs:
        t["knobs"] = knobs
    return t


def CC(**knobs):
    return [T(f"cc/{s}", **knobs) for s in "ABCD"]


LIT = "这些测试沿用 LLVM 的写法：RUN 行里的 `%mc`、`%ld` 等占位符由替换开关决定展开成 LLVM 的工具还是你的工具，CHECK 行由 FileCheck 检查；期望值全部来自 LLVM 工具的输出。"

LABS = [
    dict(
        id="tc-01", title="Object 层：ELF 读写库、one-objdump、one-readelf", phase=1, pre=[],
        goal=["写工具链共用的 ELF64 读写库（对应 llvm/lib/Object）", "写 one-readelf（节、符号、重定位、程序头）",
              "写 one-objdump 的框架与反汇编器（先覆盖 int 指令；tc-02 之后改由 TableGen 生成的表驱动）"],
        read=["ELF for the Arm 64-bit Architecture（aaelf64）与 System V gABI 的 ELF 章节", "LLVM 源码 llvm/lib/Object/ELF*.cpp 与 llvm/tools/llvm-objdump",
              "docs/spec/abi.md §4、docs/spec/tool-cli.md §6"],
        spec=["反汇编的指令文本与 llvm-objdump 完全相同（助记符、别名、操作数写法）", "readelf 的输出格式与 llvm-readelf 相同（测试对空白不敏感）"],
        steps=["定义 ELF 结构体与读取接口（节表、字符串表、符号表、重定位表）", "写 one-readelf 的各个选项", "写 A64 整数指令的译码与打印（建议与 emu 共享译码表）",
               "写 one-objdump -d/-h/-t/-r"],
        tests=[T("objdump", OBJDUMP_IMPL="one"), T("readelf", READELF_IMPL="one")], accept=LIT,
        think=["SHT_RELA 和 SHT_REL 有什么区别？AArch64 为什么只用 RELA？", "llvm-objdump 什么时候把 ORR 打印成 MOV？"]),
    dict(
        id="tc-02", title="指令描述与 one-tblgen", phase=1, pre=["tc-01"],
        goal=["实现 TableGen 语言的子集（对应 llvm/lib/TableGen）：类、记录、let、multiclass/defm、foreach、位串与运算符",
              "用它写 A64 指令描述（编码字段、汇编语法），生成编码、解码、打印和汇编匹配表（对应 utils/TableGen 的各个后端）"],
        read=["LLVM 文档：TableGen Overview、TableGen Programmer's Reference、TableGen Backend Developer's Guide",
              "LLVM 源码 llvm/lib/Target/AArch64/AArch64InstrFormats.td（看风格，不必照抄）", "docs/spec/tool-cli.md §8"],
        spec=["`one-tblgen --print-records x.td` 的输出与 `llvm-tblgen --print-records` 相同", "生成表的后端选项由你设计；生成物放在 build/toolchain/gen，在 toolchain/tblgen.cmake 里追加到 ONE_TBLGEN_OUTPUTS（见 toolchain/CMakeLists.txt）"],
        steps=["写 TableGen 的词法与语法分析", "实现记录模型、类继承、模板参数、let 覆盖", "实现 multiclass/defm、foreach 与 `!` 运算符",
               "让 --print-records 与 llvm-tblgen 一致", "写 target/aarch64/*.td 与一个生成编码表的后端，让 one-objdump 改用生成的表"],
        tests=[T("tblgen")], accept=LIT,
        think=["为什么 LLVM 要发明 TableGen，而不是直接用 C++ 描述指令？", "位串字段 `Inst{4-0} = Rd;` 在记录模型里是怎么表示的？"]),
    dict(
        id="tc-03", title="MC 层：one-mc（汇编器）", phase=1, pre=["tc-02"],
        goal=["实现 MC 层（对应 llvm/lib/MC 与 AArch64 的 AsmParser、MCCodeEmitter、ELFObjectWriter）", "解析 GNU 风格汇编、编码整数指令、处理 fixup 与重定位、写出 ELF 目标文件"],
        read=["The LLVM Target-Independent Code Generator 文档中 MC 部分", "Intro to the LLVM MC Project（LLVM 博客）", "docs/spec/tool-cli.md §5、abi.md §4"],
        spec=["`one-mc -show-encoding` 输出与 llvm-mc 相同的编码注释", "`-filetype=obj` 产出的目标文件能被 ld.lld 链接，重定位与 llvm-mc 一致",
              "非法输入以 `error:` 报错，退出码 1"],
        steps=["写汇编词法与语法（标号、伪指令、表达式）", "设计 MCInst 与操作数，接上 TableGen 生成的匹配表与编码器", "实现节、符号与两遍汇编（或 fixup 回填）",
               "实现 ELF 写出与重定位", "跑 tests/mc"],
        tests=[T("mc", r"^mc/(int|directives|reloc|errors)/", MC_IMPL="one")], accept=LIT,
        think=["`b label` 跳到同一节的局部标号时需要重定位吗？跳到另一个节呢？", "`adrp` + `add :lo12:` 的地址是如何拼出来的？"]),
    dict(
        id="tc-04", title="one-ld（对应 lld/ELF）与 one-ar", phase=1, pre=["tc-03"],
        goal=["实现静态链接器：读输入与静态库、解析符号、合并节、分配地址、应用重定位、写出可执行文件", "实现链接脚本子集（内核要用）和 one-ar"],
        read=["Linkers and Loaders（Levine）", "lld 文档与源码 lld/ELF（Driver.cpp、InputFiles.cpp、Writer.cpp、Arch/AArch64.cpp）", "docs/spec/tool-cli.md §7"],
        spec=["必须支持 abi.md §4 列出的全部重定位，并检查溢出", "未定义与重复定义按 lld 的格式报错"],
        steps=["读目标文件与静态库成员", "符号解析（强/弱、未定义、从库中抽取）", "节合并与地址分配，生成程序头", "应用重定位", "实现链接脚本子集与 -r", "写 one-ar"],
        tests=[T("link", LD_IMPL="one", AR_IMPL="one")], accept=LIT,
        think=["为什么静态库的顺序会影响链接结果？lld 是怎么处理的？", "CALL26 的跳转范围是多少？超出时 lld 会怎么做？"]),
    dict(
        id="tc-05", title="one-libc 与运行时", phase=1, pre=["tc-04"],
        goal=["按 docs/spec/libc.md 写 one-libc：启动代码、系统调用封装、字符串、stdio/printf、malloc、setjmp 等", "让同一个测试程序链接 glibc 与 one-libc 时输出完全相同"],
        read=["docs/spec/libc.md、syscalls.md", "musl libc 的源码（结构清晰，适合参考）", "The C Programming Language 第 7、8 章"],
        spec=["代码只用 OneC；只依赖 syscalls.md 中的调用", "`make libc` 产出 build/libc/crt1.o 与 libc.a"],
        steps=["写 crt1 与系统调用封装（汇编）", "写 string.h、ctype.h、stdlib.h 的基本部分", "写 malloc（brk/mmap）", "写 stdio：FILE 缓冲与 printf 家族",
               "补齐其余头文件，跑 tests/libc"],
        tests=[T("libc", LIBC_IMPL="one")],
        think=["printf 的变参是怎么按 AAPCS64 取出来的？", "为什么 stdout 接终端时行缓冲、接管道时全缓冲？"]),
    dict(
        id="tc-06", title="IR 核心：LLVM IR 解析、打印、Verifier 与 one-lli", phase=2, pre=["tc-01"],
        goal=["实现 IR 的内存表示（对应 llvm/lib/IR：Module、Function、BasicBlock、Instruction、Value、Use）",
              "实现 .ll 文本的解析器与打印器（对应 llvm/lib/AsmParser）和 Verifier", "实现解释器 one-lli（对应 lli -force-interpreter）"],
        read=["LLVM Language Reference Manual", "docs/spec/llvm-ir-subset.md", "LLVM 源码 llvm/lib/IR/Verifier.cpp、llvm/lib/ExecutionEngine/Interpreter"],
        spec=["接受 clang 为 tests 中的程序生成的 IR（属性与元数据可以忽略）", "`one-opt -passes=verify` 对非法 IR 报错退出", "one-lli 支持 llvm-ir-subset.md §6 的外部函数"],
        steps=["设计 Value/Use 结构与类型系统", "写 .ll 的词法与递归下降解析", "写打印器，保证输出能被 LLVM 工具接受", "写 Verifier（类型、支配关系、终结指令）", "写解释器"],
        tests=[T("ir/lli", LLI_IMPL="one"), T("ir/verify", OPT_IMPL="one")], accept=LIT,
        think=["SSA 的 use-def 链为什么要双向？", "phi 节点在解释执行时如何取值？"]),
    dict(
        id="tc-07", title="前端 I：预处理、词法、语法分析与诊断（对应 clang Lex/Parse）", phase=2, pre=["tc-06"],
        goal=["实现预处理器（OneC 阶段 D 的全部特性）与词法分析", "实现递归下降语法分析，构造 AST（对应 clang 的 AST 库）",
              "实现 clang 风格的诊断：文件:行:列、插入符、提示"],
        read=["Clang CFE Internals Manual", "C11 标准 §6.4（词法）与 §6.10（预处理）", "chibicc 的提交历史（如何一步步长出一个 C 编译器）", "docs/spec/onec.md"],
        spec=["`one-cc -fsyntax-only` 对合法程序退出码为 0；对错误程序报告与 clang 相同的行列号", "`one-cc -E -P` 输出预处理结果"],
        steps=["写 token 与源位置管理", "写预处理器（宏展开、#include、条件编译）", "写声明与表达式的语法分析，构造 AST", "写诊断输出", "跑 tests/cc/diag 与语法检查"],
        tests=[T("cc/diag/syntax", FE_IMPL="one"), T("cc/syntax", FE_IMPL="one")], accept=LIT,
        think=["C 的声明语法为什么难解析（例如 `T * x;`）？", "宏展开中的“蓝色油漆”规则是什么？"]),
    dict(
        id="tc-08", title="前端 II：类型系统、语义分析与 IR 生成（对应 clang Sema/CodeGen）", phase=2, pre=["tc-07"],
        goal=["实现 OneC 的类型系统与语义检查", "把 AST 降级为 alloca 形式的 LLVM IR（类似 clang -O0），遵循 AAPCS64 的参数与返回值规则"],
        read=["clang 源码 clang/lib/Sema、clang/lib/CodeGen（尤其 CGCall.cpp 与 TargetInfo 中 AArch64 的 ABI 部分）", "docs/spec/abi.md §3"],
        spec=["`one-cc -S -emit-llvm` 产出的 IR 能被 opt/llc/lli 接受", "tests/cc/A–D 的程序经你的前端加 LLVM 的其余阶段编译后，输出与 clang 相同"],
        steps=["实现类型、常量求值与隐式转换", "为表达式与语句生成 IR（变量都放在 alloca 里）", "实现函数调用的 ABI 降级（结构体的强制转换与 sret）",
               "实现全局变量与初始化器", "按阶段 A → D 逐个跑通"],
        tests=[T("cc/diag/sema", FE_IMPL="one")] + CC(FE_IMPL="one"),
        think=["为什么 clang -O0 把所有局部变量放进 alloca，再交给 mem2reg？", "`struct { long a, b, c; }` 按值返回时，IR 和汇编分别是什么样子？"]),
    dict(
        id="tc-09", title="后端 I：朴素代码生成（对应 llc -O0 / FastISel）", phase=2, pre=["tc-06"],
        goal=["实现机器指令表示（MIR）与朴素指令选择", "实现栈帧布局、序言与尾声、AAPCS64 调用约定", "实现汇编打印，产出 one-llc"],
        read=["LLVM 文档：Writing an LLVM Backend、The LLVM Target-Independent Code Generator", "LLVM 源码 llvm/lib/Target/AArch64（AArch64FastISel.cpp、AArch64FrameLowering.cpp）"],
        spec=["one-llc 的输出能被 llvm-mc 与 one-mc 汇编", "不使用超出 `-mattr` 允许的指令"],
        steps=["为每个 IR 值分配栈槽（最朴素的“全部溢出”策略）", "逐条把 IR 指令翻译成 A64 指令序列", "实现调用、参数与返回值传递",
               "实现大立即数、全局地址（adrp/add）与 switch", "跑 tests/ir/llc 与 C 测试"],
        tests=[T("ir/llc", LLC_IMPL="one")] + CC(LLC_IMPL="one"), accept=LIT,
        think=["朴素后端生成的代码慢在哪里？", "为什么栈帧要 16 字节对齐？"]),
    dict(
        id="tc-10", title="中端优化（对应 opt 与新 Pass Manager）", phase=2, pre=["tc-06"],
        goal=["实现 Pass Manager 与分析缓存", "实现支配树、mem2reg（SSA 构造）、SCCP、ADCE、GVN、LICM、SimplifyCFG、InstCombine 子集、内联"],
        read=["SSA-based Compiler Design（书）", "Cytron et al., Efficiently Computing SSA Form", "LLVM 源码 llvm/lib/Transforms/Utils/PromoteMemoryToRegister.cpp、Scalar/SCCP.cpp、Scalar/GVN.cpp"],
        spec=["`one-opt -passes=…` 的每个 pass 都保持语义（测试用 lli 执行比较）", "`default<O2>` 展开成你自己的流水线"],
        steps=["实现支配树与支配边界", "实现 mem2reg", "实现常量传播与死代码删除", "实现 GVN 与 LICM", "实现简单的内联与 SimplifyCFG"],
        tests=[T("ir/opt", OPT_IMPL="one")] + CC(OPT_IMPL="one"), accept=LIT,
        think=["phi 节点应该放在哪些基本块？", "LICM 什么时候不能把一条指令提到循环外？"]),
    dict(
        id="tc-11", title="后端 II：指令选择与寄存器分配", phase=2, pre=["tc-09", "tc-10"],
        goal=["实现基于模式匹配的指令选择（对应 SelectionDAG/GlobalISel），模式来自 TableGen 指令描述",
              "实现寄存器分配（先线性扫描，再贪心或图着色），以及窥孔优化、分支松弛、集成汇编器"],
        read=["LLVM 文档：Global Instruction Selection、The LLVM Target-Independent Code Generator 中寄存器分配", "Poletto & Sarkar, Linear Scan Register Allocation",
              "LLVM 源码 llvm/lib/CodeGen/RegAllocGreedy.cpp"],
        spec=["tests/ir/isel 检查典型模式（madd、csel、cbz、带移位的操作数、寄存器偏移寻址、逻辑立即数）", "C 测试在 one-llc -O2 下全部正确"],
        steps=["构造选择 DAG 或树，写匹配器", "计算活跃区间，实现线性扫描与溢出", "处理调用者/被调用者保存寄存器", "写窥孔优化与分支松弛",
               "让 one-llc -filetype=obj 直接输出目标文件"],
        tests=[T("ir/isel", LLC_IMPL="one"), T("ir/llc", LLC_IMPL="one")] + CC(LLC_IMPL="one"), accept=LIT,
        think=["为什么要先选择指令再分配寄存器？反过来有什么问题？", "线性扫描与图着色的复杂度和质量各如何？"]),
    dict(
        id="tc-12", title="浮点与 SIMD 编码", phase=3, pre=["tc-11", "tc-03"],
        goal=["前端支持 float/double（OneC 阶段 E），后端实现 FP 寄存器与调用约定（含 HFA）", "MC 层补齐 fp、neon、sve2 指令的描述、编码与反汇编"],
        read=["docs/spec/abi.md §3", "Arm ARM C7 与 SVE 指令编码", "LLVM 源码 AArch64InstrFormats.td 中 SIMD 与 SVE 部分"],
        spec=["tests/mc 的 fp/neon/sve2 编码与 llvm-mc 一致", "tests/cc/E 经你的前端与后端编译后输出与 clang 相同"],
        steps=["扩展 TableGen 描述到 FP/SIMD/SVE 指令", "实现浮点类型、常量与转换的 IR 生成", "实现 FP 寄存器类与 AAPCS64 的浮点规则", "跑测试"],
        tests=[T("mc", r"^mc/(fp|neon|sve2)/", MC_IMPL="one"), T("cc/E", FE_IMPL="one", LLC_IMPL="one")], accept=LIT,
        think=["HFA 规则对 `struct { float x, y, z; }` 意味着什么？", "SVE 指令的编码为什么比 NEON 更规整？"]),
    dict(
        id="tc-13", title="向量化：ACLE intrinsics 与 SVE2 自动向量化", phase=3, pre=["tc-12"],
        goal=["实现 arm_neon.h 与 arm_sve.h 的子集（包括 SVE 无尺寸类型），以及 IR 中的定长与可伸缩向量",
              "实现循环向量化（对应 LoopVectorize）：VLA 谓词化循环、NEON 定宽回退、简单的代价模型"],
        read=["Arm C Language Extensions（ACLE）for SVE", "LLVM 文档：Auto-Vectorization in LLVM、Vector Predication", "LLVM 源码 llvm/lib/Transforms/Vectorize/LoopVectorize.cpp"],
        spec=["tests/cc/F 的 intrinsics 程序输出与 clang 相同", "tests/cc/vector 检查 `-O2 --features sve2` 下典型循环生成 whilelo 谓词化循环"],
        steps=["实现 `<vscale x N x T>` 类型与 llvm.vscale", "实现 intrinsics 的前端与后端降级", "实现循环合法性分析（可数循环、无依赖）",
               "生成 VLA 循环（whilelo + 谓词化访存），再加 NEON 定宽版本", "在 one-emu 上比较不同 VL 下的指令数"],
        tests=[T("cc/F", FE_IMPL="one", OPT_IMPL="one", LLC_IMPL="one"), T("cc/vector", FE_IMPL="one", OPT_IMPL="one", LLC_IMPL="one")], accept=LIT,
        think=["为什么 SVE 让“循环剩余部分”消失了？", "向量化的归约为什么会改变浮点结果？编译器何时允许这样做？"]),
    dict(
        id="tc-14", title="驱动与自举（对应 clang driver）", phase=4, pre=["tc-13", "tc-05"],
        goal=["实现 one-cc 驱动：解析 clang 兼容选项，串起前端、优化、后端、集成汇编器与链接器",
              "三阶段自举：用 clang 编出的 stage1 编 stage2，再用 stage2 编 stage3，stage2 与 stage3 一致", "用自研工具链构建整个 OneOS（含桌面）"],
        read=["clang 文档：Driver Design & Internals", "Ken Thompson, Reflections on Trusting Trust"],
        spec=["one-cc 支持 tool-cli.md §1 的全部模式与选项", "`make all FE_IMPL=one OPT_IMPL=one LLC_IMPL=one MC_IMPL=one LD_IMPL=one` 构建出的 OneOS 能启动到桌面"],
        steps=["写驱动：选项解析、阶段编排、临时文件", "用 one-cc 编译工具链自身，修复暴露出的 OneC 缺口", "完成三阶段自举并比较产物",
               "用自研工具链重建 libc、OneOS 和桌面", "在 OneOS 的终端里运行 one-cc 编译一个程序（M10）"],
        tests=[T("cc/driver", FE_IMPL="one", MC_IMPL="one", LD_IMPL="one", LIBC_IMPL="one"), T("cc/selfhost")], accept=LIT,
        think=["为什么 stage2 与 stage3 应当逐字节相同？如果不同说明什么？", "自举之后，你的编译器还“依赖” clang 吗？"]),
]
