# One entry point. Compilation is CMake; `make all` configures and builds.
# `make test` and the other course commands call tools/onetest directly.

include mk/config.mk
include mk/toolchain.mk
include mk/platform.mk

CMAKE ?= cmake
KERNEL_FEATURES ?= int
USER_FEATURES   ?= int
LIBC_FEATURES   ?= int
VLEN            ?= 128
DIFFTEST        ?= 0
TRACE           ?= 0

CMAKE_DEFS = \
	-G Ninja \
	-DONE_ARTIFACT_DIR="$(BUILD)" \
	-DCMAKE_C_COMPILER="$(HOST_CC)" \
	-DCMAKE_CXX_COMPILER="$(HOST_CXX)" \
	-DFE_IMPL="$(FE_IMPL)" \
	-DOPT_IMPL="$(OPT_IMPL)" \
	-DLLC_IMPL="$(LLC_IMPL)" \
	-DMC_IMPL="$(MC_IMPL)" \
	-DLD_IMPL="$(LD_IMPL)" \
	-DLIBC_IMPL="$(LIBC_IMPL)" \
	-DAR_IMPL="$(AR_IMPL)" \
	-DLLI_IMPL="$(LLI_IMPL)" \
	-DOBJDUMP_IMPL="$(OBJDUMP_IMPL)" \
	-DREADELF_IMPL="$(READELF_IMPL)" \
	-DPLATFORM="$(PLATFORM)" \
	-DUSER_RUN="$(USER_RUN)" \
	-DGUI="$(GUI)" \
	-DNET="$(NET)" \
	-DSVE_VL="$(SVE_VL)" \
	-DKERNEL_FEATURES="$(KERNEL_FEATURES)" \
	-DUSER_FEATURES="$(USER_FEATURES)" \
	-DLIBC_FEATURES="$(LIBC_FEATURES)" \
	-DEMU_PKGS="$(EMU_PKGS)" \
	-DVLEN="$(VLEN)" \
	-DDIFFTEST="$(DIFFTEST)" \
	-DTRACE="$(TRACE)" \
	-DONE_SANITIZE="$(if $(filter 1,$(SANITIZE)),ON,OFF)"

.DEFAULT_GOAL := help

.PHONY: help configure all emu toolchain libc os rtl rtl-lint \
        test status validate-ref golden doctor run note print-config labs-docs fix-eol clean

help:
	@echo "One — Armv9 一体化系统课程仓库"
	@echo ""
	@echo "  cmake -G Ninja -S . -B build    配置（也可以只用下面的 make all）"
	@echo "  cmake --build build             构建所有组件"
	@echo "  make all                        配置并构建（emu、toolchain、libc、os、rtl）"
	@echo "  make test LAB=emu-02            运行某个实验的验收测试"
	@echo "  make test SUITE=cc              运行某个测试目录，可叠加替换开关"
	@echo "  make status                     查看实验与里程碑进度"
	@echo "  make validate-ref               用参照工具跑全部测试"
	@echo "  make golden SUITE=...           用参照工具重新生成黄金数据"
	@echo "  make run                        启动 OneOS（PLATFORM=qemu|emu|rtl GUI=on|off NET=user|netsim|off）"
	@echo "  make note LAB=emu-02            从模板生成学习笔记"
	@echo "  make doctor                     环境自检"
	@echo "  make print-config               打印当前解析出的工具与开关"
	@echo ""
	@echo "  替换开关：FE_IMPL OPT_IMPL LLC_IMPL MC_IMPL LD_IMPL LIBC_IMPL AR_IMPL LLI_IMPL"
	@echo "            OBJDUMP_IMPL READELF_IMPL（ref|one），PLATFORM USER_RUN GUI NET SVE_VL"
	@echo "  RTL：make -C arch/rtl VLEN=256 DIFFTEST=1 TRACE=1"

configure:
	$(CMAKE) -S $(ONE_ROOT) -B $(BUILD) $(CMAKE_DEFS)

all emu toolchain libc os rtl rtl-lint: configure
	$(CMAKE) --build $(BUILD) --target $@ $(if $(JOBS),-j $(JOBS))

test:
	$(ONETEST) run $(if $(LAB),--lab $(LAB)) $(if $(SUITE),--suite $(SUITE)) \
	    $(if $(FILTER),--filter '$(FILTER)') $(if $(JOBS),-j $(JOBS)) $(if $(V),-v) $(if $(RECORD),--record)

status:
	$(ONETEST) status $(if $(RUN),--run)

validate-ref:
	$(ONETEST) run --all --ref $(if $(JOBS),-j $(JOBS))

golden:
	$(ONETEST) golden $(if $(SUITE),--suite $(SUITE))

doctor:
	bash scripts/doctor.sh

run:
	$(ONETEST) boot

note:
	@test -n "$(LAB)" || { echo "usage: make note LAB=emu-02"; exit 2; }
	$(ONETEST) note $(LAB)

print-config:
	$(ONETEST) config

labs-docs:
	$(PYTHON) tools/gen/gen_labs.py

fix-eol:
	$(PYTHON) scripts/fix-eol.py

clean:
	@if [ -f $(BUILD)/build.ninja ]; then $(CMAKE) --build $(BUILD) --target clean; fi
	rm -rf $(BUILD)/emu $(BUILD)/toolchain $(BUILD)/libc $(BUILD)/os $(BUILD)/rtl $(BUILD)/tests $(BUILD)/onetest
