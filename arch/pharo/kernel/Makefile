# SPDX-License-Identifier: GPL-2.0
always-$(KBUILD_BUILTIN) := vmlinux.sections

obj-y += setup.o console.o irq.o process.o time.o reboot.o

# The table of sections is preprocessed like a linker script, so that it
# can follow the configuration. It holds one rule per line; a macro may
# separate its rules with semicolons.
quiet_cmd_cpp_sections = SECTBL  $@
      cmd_cpp_sections = $(CPP) $(cpp_flags) -P -D__ASSEMBLY__ -x assembler-with-cpp $< | \
			 tr ';' '\n' | sed -e 's/^[ \t]*//' -e '/^$$/d' > $@

$(obj)/vmlinux.sections: $(src)/vmlinux.sections.S FORCE
	$(call if_changed_dep,cpp_sections)

targets += vmlinux.sections
