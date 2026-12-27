include ../mk/config.mk
KERNEL_FEATURES ?= int
USER_FEATURES   ?= int
all:
	$(MAKE) -C $(ONE_ROOT) os KERNEL_FEATURES=$(KERNEL_FEATURES) USER_FEATURES=$(USER_FEATURES)
clean:
	$(MAKE) -C $(ONE_ROOT) clean
.PHONY: all clean
