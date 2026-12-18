// tests/ht_test_abi.asm — C ABI test shim exposing Hypertext core functions
// Build with: sapphire build --emit obj --target sysv_x64|aapcs64 -o build/ht_test.o tests/ht_test_abi.asm

import "std/mem.asm" as mem
import "hypertext/rt.asm" as rt
import "hypertext/tables.asm" as tables
import "hypertext/cjk_tables.asm" as cjk
import "hypertext/scan.asm" as scan
import "hypertext/dom.asm" as dom
import "hypertext/encoding.asm" as enc
import "hypertext/tokenizer.asm" as tok
import "hypertext/tree.asm" as tree
import "hypertext/serialize.asm" as ser
import "hypertext/api.asm" as api

export ht_dom_init, function
export ht_dom_reset, function
export ht_dom_node, function
export ht_dom_atom_str, function
export ht_dom_intern_atom, function
export ht_dom_str_ptr, function
export ht_dom_attr_at, function
export ht_dom_template_content, function
export ht_dom_doctype_extra, function
export ht_enc_sniff, function
export ht_enc_name, function
export ht_tok_init, function
export ht_tok_destroy, function
export ht_tok_feed, function
export ht_tok_end, function
export ht_tok_set_state, function
export ht_tok_set_cdata_allowed, function
export ht_tok_set_last_start, function
export ht_tok_set_scripting, function
export ht_tok_next, function
export ht_tree_init, function
export ht_tree_destroy, function
export ht_tree_feed, function
export ht_tree_end, function
export ht_tree_run, function
export ht_tree_fragment_init, function
export ht_tree_root, function
export ht_parse_utf8, function
export ht_serialize_html, function
export ht_serialize_fragment, function
export ht_dump_tree, function

alias ht_dom_init             = dom.init
alias ht_dom_reset            = dom.reset
alias ht_dom_node             = dom.node
alias ht_dom_atom_str         = dom.atom_str
alias ht_dom_intern_atom      = dom.intern_atom
alias ht_dom_str_ptr          = dom.str_ptr
alias ht_dom_attr_at          = dom.attr_at
alias ht_dom_template_content = dom.template_content
alias ht_dom_doctype_extra    = dom.doctype_extra
alias ht_enc_sniff            = enc.sniff
alias ht_enc_name             = tables.encoding_name
alias ht_tok_init             = tok.tok_init
alias ht_tok_destroy          = tok.tok_destroy
alias ht_tok_feed             = tok.tok_feed
alias ht_tok_end              = tok.tok_end
alias ht_tok_set_state        = tok.tok_set_state
alias ht_tok_set_cdata_allowed = tok.tok_set_cdata_allowed
alias ht_tok_set_last_start   = tok.tok_set_last_start
alias ht_tok_set_scripting    = tok.tok_set_scripting
alias ht_tok_next             = tok.tok_next
alias ht_tree_init            = tree.parser_init
alias ht_tree_destroy         = tree.parser_destroy
alias ht_tree_feed            = tree.parser_feed
alias ht_tree_end             = tree.parser_end
alias ht_tree_run             = tree.parser_run
alias ht_tree_fragment_init   = tree.parser_fragment_init
alias ht_tree_root            = tree.parser_root_element
alias ht_parse_utf8           = api.parse_utf8
alias ht_serialize_html       = api.serialize_html
alias ht_serialize_fragment   = api.serialize_fragment
alias ht_dump_tree            = api.dump_tree

region rodata, alloc, align=16
	emit tables.rodata
	emit cjk.rodata
	emit enc.rodata
	emit tok.rodata
	emit tree.rodata
	emit ser.rodata
end

region text, alloc, exec, align=16
	emit scan.text
	emit rt.text
	emit mem.text
	emit tables.text
	emit cjk.text
	emit dom.text
	emit enc.text
	emit tok.text
	emit tree.text
	emit ser.text
	emit api.text
end
