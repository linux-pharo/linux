# SPDX-License-Identifier: GPL-2.0
always-$(KBUILD_BUILTIN) := vmlinux.sections

obj-y += setup.o console.o irq.o process.o time.o reboot.o
obj-y += syscall.o signal.o traps.o ptrace.o
obj-$(CONFIG_BINFMT_PHARO) += binfmt.o
obj-$(CONFIG_PHARO_NET) += net.o
obj-$(CONFIG_PHARO_DISK) += disk.o
obj-$(CONFIG_PHARO_KVM) += kvm.o
obj-$(CONFIG_PHARO_RTC) += rtc.o
obj-$(CONFIG_PHARO_IDENTITY) += identity.o
obj-$(CONFIG_KALLSYMS) += kallsyms.o

# The table of system calls is filled with the default and then overwritten.
CFLAGS_syscall.o += $(call cc-disable-warning, override-init)
CFLAGS_syscall.o += $(call cc-disable-warning, initializer-overrides)

# The table of sections is preprocessed like a linker script, so that it
# can follow the configuration. It holds one rule per line; a macro may
# separate its rules with semicolons.
quiet_cmd_cpp_sections = SECTBL  $@
      cmd_cpp_sections = $(CPP) $(cpp_flags) -P -D__ASSEMBLY__ -x assembler-with-cpp $< | \
			 tr ';' '\n' | sed -e 's/^[ \t]*//' -e '/^$$/d' > $@

$(obj)/vmlinux.sections: $(src)/vmlinux.sections.S FORCE
	$(call if_changed_dep,cpp_sections)

targets += vmlinux.sections
