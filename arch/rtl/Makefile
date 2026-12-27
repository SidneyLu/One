include ../../mk/config.mk
VLEN     ?= 128
DIFFTEST ?= 0
TRACE    ?= 0
all:
	$(MAKE) -C $(ONE_ROOT) rtl VLEN=$(VLEN) DIFFTEST=$(DIFFTEST) TRACE=$(TRACE)
lint:
	$(MAKE) -C $(ONE_ROOT) rtl-lint VLEN=$(VLEN) DIFFTEST=$(DIFFTEST) TRACE=$(TRACE)
clean:
	$(MAKE) -C $(ONE_ROOT) clean
.PHONY: all lint clean
