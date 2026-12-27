include ../../mk/config.mk
LIBC_FEATURES ?= int
all:
	$(MAKE) -C $(ONE_ROOT) libc LIBC_FEATURES=$(LIBC_FEATURES)
clean:
	$(MAKE) -C $(ONE_ROOT) clean
.PHONY: all clean
