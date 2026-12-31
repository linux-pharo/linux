# SPDX-License-Identifier: GPL-2.0
#
# The kernel is not linked to machine code. Every object is LLVM bitcode,
# and the image is one bitcode module (vmlinux.bc) next to the table that
# stands in for the linker script (vmlinux.sections):
#
#	make ARCH=pharo LLVM=1 tinyconfig
#	make ARCH=pharo LLVM=1 vmlinux.bc
#
# Both are read by the translator (llvm2pharo), which turns each function
# into a method of a Pharo image.

# Objects are bitcode. The flag goes through CC_FLAGS_LTO, the name Kbuild
# already filters out where it needs real assembler output (bounds.s,
# asm-offsets.s) or a real object (scripts/mod/empty.o).
CC_FLAGS_LTO	:= -emit-llvm
export CC_FLAGS_LTO
KBUILD_CFLAGS	+= $(CC_FLAGS_LTO)

# EXPORT_SYMBOL() writes ELF assembler directives. There are no modules.
KBUILD_CPPFLAGS	+= -D__DISABLE_EXPORTS

# No C library stands behind the kernel: keep clang from turning calls
# such as printk("...\n") into calls of functions that do not exist.
KBUILD_CFLAGS	+= -ffreestanding

LLVM_LINK	?= $(LLVM_PREFIX)llvm-link$(LLVM_SUFFIX)

# vmlinux.a lists every built-in object in link order; the libraries follow.
# init/version-timestamp.o carries the banner and is made last, as it is
# for a linked vmlinux.
quiet_cmd_llvm_link = LLVMLNK $@
      cmd_llvm_link = $(LLVM_LINK) -o $@ \
			$$($(AR) t vmlinux.a) \
			$$(for a in $(KBUILD_VMLINUX_LIBS); do $(AR) t $$a; done) \
			init/version-timestamp.o

PHONY += vmlinux.bc
vmlinux.bc: vmlinux.a $(KBUILD_VMLINUX_LIBS)
	$(Q)$(MAKE) $(build)=init init/version-timestamp.o
	$(call cmd,llvm_link)

CLEAN_FILES += vmlinux.bc

define archhelp
  echo  '* vmlinux.bc     - The kernel as one LLVM bitcode module. Its layout'
  echo  '                   table is arch/pharo/kernel/vmlinux.sections'
endef
