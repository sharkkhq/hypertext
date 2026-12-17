// hypertext/lib.asm — Hypertext Public Sapphire/Hydro Embedding API
// Freestanding, OS-agnostic, zero libc, zero mutable global state.
// Zero-byte on import: callers emit `lib.rodata` and `lib.text`.
//
// hydro: function parse_utf8(doc: *dom.Doc, src: *const u8, len: u64, scripting: u32): u32
// hydro: function parse_html(doc: *dom.Doc, src: *const u8, len: u64, transport_enc: u32, scripting: u32): u32
// hydro: function parse_fragment_utf8(doc: *dom.Doc, context_ns: u32, context_atom: u32, src: *const u8, len: u64, scripting: u32): u32
// hydro: function serialize_html(doc: *dom.Doc, root: u32, buf: *u8, cap: u64, scripting: u32): u64
// hydro: function serialize_fragment_buf(doc: *dom.Doc, target: u32, buf: *u8, cap: u64, scripting: u32): u64
// hydro: function dump_tree(doc: *dom.Doc, root: u32, buf: *u8, cap: u64): u64
// hydro: function serialize_node(doc: *dom.Doc, root: u32, out: *ser.Out)
// hydro: function serialize_fragment(doc: *dom.Doc, target: u32, out: *ser.Out)
// hydro: function doc_init(doc: *dom.Doc, alloc_fn: u64, free_fn: u64, alloc_ctx: u64): u32
// hydro: function doc_reset(doc: *dom.Doc)
// hydro: function doc_node(doc: *const dom.Doc, id: u32): *dom.DomNode
// hydro: function doc_attr_at(doc: *const dom.Doc, el_id: u32, i: u32): *dom.Attr
// hydro: function atom_str(doc: *const dom.Doc, aid: u32): (*const u8, u64)
// hydro: function intern_atom(doc: *dom.Doc, ptr: *const u8, len: u64): u32
// hydro: function str_ptr(doc: *const dom.Doc, off: u32): *u8
// hydro: function create_element(doc: *dom.Doc, ns: u32, name_atom: u32): u32
// hydro: function create_text(doc: *dom.Doc, ptr: *const u8, len: u32): u32
// hydro: function create_comment(doc: *dom.Doc, ptr: *const u8, len: u32): u32
// hydro: function create_pi(doc: *dom.Doc, target_ptr: *const u8, target_len: u64, data_ptr: *const u8, data_len: u32): u32
// hydro: function create_doctype(doc: *dom.Doc, name_atom: u32, pub_ptr: *const u8, pub_len: u32, sys_ptr: *const u8, sys_len: u32): u32
// hydro: function template_content(doc: *const dom.Doc, el_id: u32): u32
// hydro: function doctype_extra(doc: *const dom.Doc, id: u32): *u32
// hydro: function append_child(doc: *dom.Doc, parent: u32, child: u32): bool
// hydro: function insert_before(doc: *dom.Doc, parent: u32, child: u32, ref: u32): bool
// hydro: function remove_child(doc: *dom.Doc, parent: u32, child: u32): bool
// hydro: function parent_of(doc: *const dom.Doc, id: u32): u32
// hydro: function first_child_of(doc: *const dom.Doc, id: u32): u32
// hydro: function next_sibling_of(doc: *const dom.Doc, id: u32): u32
// hydro: function prev_sibling_of(doc: *const dom.Doc, id: u32): u32
// hydro: function last_child_of(doc: *const dom.Doc, id: u32): u32
// hydro: function find_element(doc: *const dom.Doc, root_id: u32, ns: u32, name_atom: u32): u32
// hydro: function set_attr(doc: *dom.Doc, el_id: u32, name_atom: u32, ns: u32, val_ptr: *const u8, val_len: u32): bool
// hydro: function parser_init(p: *tree.Parser, doc: *dom.Doc, scripting: u32): u32
// hydro: function parser_fragment_init(p: *tree.Parser, doc: *dom.Doc, context_ns: u32, context_atom: u32, scripting: u32): u32
// hydro: function parser_feed(p: *tree.Parser, src: *const u8, len: u64): u32
// hydro: function parser_end(p: *tree.Parser)
// hydro: function parser_run(p: *tree.Parser): u32
// hydro: function parser_destroy(p: *tree.Parser)
// hydro: function parser_root_element(p: *const tree.Parser): u32

module_version 1, 0, 0

import "std/mem.asm" as mem
import "hypertext/rt.asm" as rt
import "hypertext/scan.asm" as scan
import "hypertext/tables.asm" as tables
import "hypertext/dom.asm" as dom
import "hypertext/encoding.asm" as enc
import "hypertext/tokenizer.asm" as tok
import "hypertext/tree.asm" as tree
import "hypertext/serialize.asm" as ser
import "hypertext/api.asm" as api

// High-level parse / serialize / dump
alias parse_utf8          = api.parse_utf8
alias parse_html          = api.parse_html
alias parse_fragment_utf8 = api.parse_fragment_utf8
alias serialize_html      = api.serialize_html
alias serialize_fragment_buf = api.serialize_fragment
alias dump_tree           = api.dump_tree

// Streaming serializer (Out struct with callback or fixed buffer)
alias serialize_node      = ser.serialize_node
alias serialize_fragment  = ser.serialize_fragment
alias dump_tree_out       = ser.dump_tree

// DOM core
alias doc_init            = dom.init
alias doc_reset           = dom.reset
alias doc_node            = dom.node
alias doc_attr_at         = dom.attr_at
alias atom_str            = dom.atom_str
alias intern_atom         = dom.intern_atom
alias str_ptr             = dom.str_ptr
alias create_element      = dom.create_element
alias create_text         = dom.create_text
alias create_comment      = dom.create_comment
alias create_docfrag      = dom.create_docfrag
alias create_pi           = dom.create_pi
alias create_doctype      = dom.create_doctype
alias template_content    = dom.template_content
alias doctype_extra       = dom.doctype_extra
alias append_child        = dom.append_child
alias insert_before       = dom.insert_before
alias remove_child        = dom.remove_child
alias parent_of           = dom.parent_of
alias first_child_of      = dom.first_child_of
alias next_sibling_of     = dom.next_sibling_of
alias prev_sibling_of     = dom.prev_sibling_of
alias last_child_of       = dom.last_child_of
alias find_element        = dom.find_element
alias set_attr            = dom.set_attr
alias set_attr_raw        = dom.set_attr_raw
alias remove_attr         = dom.remove_attr

// Encoding
alias decode_to_doc       = enc.decode_to_doc
alias free_decoded        = enc.free_decoded
alias sniff_encoding      = enc.sniff

// Tokenizer
alias tokenizer_init      = tok.tok_init
alias tokenizer_destroy   = tok.tok_destroy
alias tokenizer_feed      = tok.tok_feed
alias tokenizer_end       = tok.tok_end
alias tokenizer_next      = tok.tok_next
alias tokenizer_set_state = tok.tok_set_state
alias tokenizer_set_scripting = tok.tok_set_scripting

// Tree builder
alias parser_init         = tree.parser_init
alias parser_destroy      = tree.parser_destroy
alias parser_feed         = tree.parser_feed
alias parser_end          = tree.parser_end
alias parser_run          = tree.parser_run
alias parser_fragment_init = tree.parser_fragment_init
alias parser_root_element = tree.parser_root_element

region rodata, align=16
	emit tables.rodata
	emit enc.rodata
	emit tok.rodata
	emit tree.rodata
	emit ser.rodata
end

region text, align=16
	emit scan.text
	emit rt.text
	emit mem.text
	emit tables.text
	emit dom.text
	emit enc.text
	emit tok.text
	emit tree.text
	emit ser.text
	emit api.text
end
