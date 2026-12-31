// SPDX-License-Identifier: GPL-2.0
/*
 * The table of symbols is made by a second round of the linker, and this
 * kernel is not linked: methods have names, but no addresses to look up.
 * The table is empty, so a function pointer is printed as its number and
 * /proc/kallsyms has no lines.
 */
#include <linux/types.h>

#include "../../../kernel/kallsyms_internal.h"

const int kallsyms_offsets[1];
const u8 kallsyms_names[1];
const unsigned int kallsyms_num_syms;
const char kallsyms_token_table[1];
const u16 kallsyms_token_index[1];
const unsigned int kallsyms_markers[1];
const u8 kallsyms_seqs_of_names[1];
