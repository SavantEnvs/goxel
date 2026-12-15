# Out-of-tree object build of goxel's own sources (everything under src/ except
# src/main.c, which holds the GLFW/GTK application main). Mirrors SConstruct's
# CPPPATH/-include/-std flags; the object dir is chosen by OBJDIR so the
# sanitized fuzz build and the plain test build never share objects.
SRCS := $(sort $(filter-out src/main.c,$(shell find src -name '*.c' -o -name '*.cpp')))
OBJDIR ?= mayhem/build/fuzz
OBJS := $(patsubst %,$(OBJDIR)/%.o,$(SRCS))
EXTRA_FLAGS ?=
CPPFLAGS := -include src/config.h -Isrc -I. -Iext_src -Iext_src/uthash \
            -Iext_src/stb -Iext_src/nfd -Iext_src/noc -Iext_src/xxhash \
            -Iext_src/meshoptimizer
WFLAGS := -w

all: $(OBJDIR)/libgoxel.a

$(OBJDIR)/libgoxel.a: $(OBJS)
	rm -f $@
	ar rcs $@ $^

$(OBJDIR)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(CC) -std=gnu99 $(CPPFLAGS) $(WFLAGS) $(EXTRA_FLAGS) -MMD -MP -c $< -o $@

$(OBJDIR)/%.cpp.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++17 -Wno-narrowing $(CPPFLAGS) $(WFLAGS) $(EXTRA_FLAGS) -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d)
