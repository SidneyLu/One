# Unused. Host programs are built by CMake (see CMakeLists.txt). Kept so older
# notes that mention mk/host.mk still find the flags they describe.

OBJDIR := $(BUILD)/$(COMPONENT)/obj

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) $(DEPFLAGS) $(CPPFLAGS) -c $< -o $@

# objs_of(sources) -> object paths
objs_of = $(patsubst %.c,$(OBJDIR)/%.o,$(1))

-include $(shell find $(OBJDIR) -name '*.d' 2>/dev/null)
