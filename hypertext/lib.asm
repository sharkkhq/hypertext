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
// hydro: function serialize_html_shadow(doc: *dom.Doc, root: u32, buf: *u8, cap: u64, scripting: u32, include_shadow: u32): u64
// hydro: function serialize_fragment_shadow(doc: *dom.Doc, target: u32, buf: *u8, cap: u64, scripting: u32, include_shadow: u32): u64
// hydro: function serialize_html_cb(doc: *dom.Doc, root: u32, write_fn: u64, ctx: u64, scripting: u32): u64
// hydro: function serialize_fragment_cb(doc: *dom.Doc, target: u32, write_fn: u64, ctx: u64, scripting: u32): u64
// hydro: function dump_tree_cb(doc: *dom.Doc, root: u32, write_fn: u64, ctx: u64): u64
// hydro: function serialize_node(doc: *dom.Doc, root: u32, out: *ser.Out)
// hydro: function serialize_fragment(doc: *dom.Doc, target: u32, out: *ser.Out)
// hydro: function dump_tree_out(doc: *dom.Doc, root: u32, out: *ser.Out)
// hydro: function doc_init(doc: *dom.Doc, alloc_fn: u64, free_fn: u64, alloc_ctx: u64): u32
// hydro: function doc_reset(doc: *dom.Doc)
// hydro: function doc_destroy(doc: *dom.Doc)
// hydro: function doc_ensure_root(doc: *dom.Doc): u32
// hydro: function doc_root(doc: *const dom.Doc): u32
// hydro: function doc_doctype(doc: *const dom.Doc): u32
// hydro: function doc_quirks_mode(doc: *const dom.Doc): u32
// hydro: function doc_node_count(doc: *const dom.Doc): u32
// hydro: function doc_node(doc: *const dom.Doc, id: u32): *dom.DomNode
// hydro: function doc_attr_at(doc: *const dom.Doc, el_id: u32, i: u32): *dom.Attr
// hydro: function atom_str(doc: *const dom.Doc, aid: u32): (*const u8, u64)
// hydro: function intern_atom(doc: *dom.Doc, ptr: *const u8, len: u64): u32
// hydro: function intern_atom_lower(doc: *dom.Doc, ptr: *const u8, len: u64): u32
// hydro: function str_ptr(doc: *const dom.Doc, off: u32): *u8
// hydro: function create_element(doc: *dom.Doc, ns: u32, name_atom: u32): u32
// hydro: function create_text(doc: *dom.Doc, ptr: *const u8, len: u32): u32
// hydro: function create_comment(doc: *dom.Doc, ptr: *const u8, len: u32): u32
// hydro: function create_docfrag(doc: *dom.Doc): u32
// hydro: function create_pi(doc: *dom.Doc, target_ptr: *const u8, target_len: u64, data_ptr: *const u8, data_len: u32): u32
// hydro: function create_doctype(doc: *dom.Doc, name_atom: u32, pub_ptr: *const u8, pub_len: u32, sys_ptr: *const u8, sys_len: u32): u32
// hydro: function template_content(doc: *const dom.Doc, el_id: u32): u32
// hydro: function attach_shadow(doc: *dom.Doc, host_id: u32, flags: u32): u32
// hydro: function shadow_root(doc: *const dom.Doc, host_id: u32): u32
// hydro: function shadow_flags(doc: *const dom.Doc, shadow_id: u32): u32
// hydro: function shadow_host(doc: *const dom.Doc, shadow_id: u32): u32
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
// hydro: function get_attr(doc: *const dom.Doc, el_id: u32, name_atom: u32, ns: u32): (*const u8, u32)
// hydro: function get_attr_view(doc: *const dom.Doc, el_id: u32, name_atom: u32, ns: u32): (*const u8, u64)
// hydro: function set_attr(doc: *dom.Doc, el_id: u32, name_atom: u32, ns: u32, val_ptr: *const u8, val_len: u32): bool
// hydro: function set_attr_raw(doc: *dom.Doc, el_id: u32, name_atom: u32, ns: u32, val_ptr: *const u8, val_len: u32): bool
// hydro: function remove_attr(doc: *dom.Doc, el_id: u32, name_atom: u32, ns: u32): bool
// hydro: function node_text(doc: *const dom.Doc, id: u32): (*const u8, u64)
// hydro: function set_text(doc: *dom.Doc, id: u32, ptr: *const u8, len: u32): bool
// hydro: function get_element_by_id(doc: *const dom.Doc, root_id: u32, id_ptr: *const u8, id_len: u32): u32
// hydro: function has_class(doc: *const dom.Doc, el_id: u32, cls_ptr: *const u8, cls_len: u32): bool
// hydro: function clone_node(doc: *dom.Doc, src_id: u32, deep: u32): u32
// hydro: function text_content(doc: *const dom.Doc, root_id: u32, dst: *u8, cap: u64): u64
// hydro: function set_inner_html(doc: *dom.Doc, el_id: u32, src: *const u8, len: u64, scripting: u32): u32
// hydro: function set_mutation_hooks(doc: *dom.Doc, hooks: *dom.MutationHooks)
// hydro: function decode_to_doc(doc: *dom.Doc, src: *const u8, len: u64, transport_enc: u32, out: *enc.DecodedInput): u32
// hydro: function free_decoded(doc: *dom.Doc, di: *enc.DecodedInput)
// hydro: function sniff_encoding(doc: *dom.Doc, src: *const u8, len: u64, transport_enc: u32): (u32, u32)
// hydro: function encoding_lookup(ptr: *const u8, len: u64): u32
// hydro: function encoding_name(enc_id: u32): (*const u8, u64)
// hydro: function tokenizer_init(tok: *tok.Tok, doc: *dom.Doc): u32
// hydro: function tokenizer_destroy(tok: *tok.Tok)
// hydro: function tokenizer_feed(tok: *tok.Tok, src: *const u8, len: u64): u32
// hydro: function tokenizer_feed_borrowed(tok: *tok.Tok, src: *const u8, len: u64): u32
// hydro: function tokenizer_insert_input(tok: *tok.Tok, src: *const u8, len: u64): u32
// hydro: function tokenizer_end(tok: *tok.Tok)
// hydro: function tokenizer_next(tok: *tok.Tok, out: *tok.Token): u32
// hydro: function tokenizer_set_state(tok: *tok.Tok, st: u32)
// hydro: function tokenizer_set_scripting(tok: *tok.Tok, on: u32)
// hydro: function tokenizer_set_borrow_chars(tok: *tok.Tok, on: u32)
// hydro: function tokenizer_set_error_cb(tok: *tok.Tok, fn_ptr: u64, ctx: u64)
// hydro: function parser_init(p: *tree.Parser, doc: *dom.Doc, scripting: u32): u32
// hydro: function parser_fragment_init(p: *tree.Parser, doc: *dom.Doc, context_ns: u32, context_atom: u32, scripting: u32): u32
// hydro: function parser_feed(p: *tree.Parser, src: *const u8, len: u64): u32
// hydro: function parser_feed_borrowed(p: *tree.Parser, src: *const u8, len: u64): u32
// hydro: function parser_end(p: *tree.Parser)
// hydro: function parser_run(p: *tree.Parser): u32
// hydro: function parser_destroy(p: *tree.Parser)
// hydro: function parser_root_element(p: *const tree.Parser): u32
// hydro: function parser_set_pause_on_script(p: *tree.Parser, on: u32)
// hydro: function parser_script_node(p: *const tree.Parser): u32
// hydro: function parser_insert_input(p: *tree.Parser, src: *const u8, len: u64): u32
// hydro: function parser_set_max_depth(p: *tree.Parser, max_depth: u32)
// hydro: function parser_set_allow_declarative_shadow_roots(p: *tree.Parser, on: u32)
// hydro: function parser_feed_borrowed_nocr(p: *tree.Parser, src: *const u8, len: u64): u32
// hydro: function parser_set_error_cb(p: *tree.Parser, fn_ptr: u64, ctx: u64)
// hydro: function parser_set_encoding(p: *tree.Parser, enc_id: u32, tentative: u32)
// hydro: function parser_detected_encoding(p: *const tree.Parser): u32

module_version 1, 0, 0

import "std/mem.asm" as mem
import "hypertext/rt.asm" as rt
import "hypertext/scan.asm" as scan
import "hypertext/tables.asm" as tables
import "hypertext/cjk_tables.asm" as cjk
import "hypertext/dom.asm" as dom
import "hypertext/encoding.asm" as enc
import "hypertext/tokenizer.asm" as tok
import "hypertext/tree.asm" as tree
import "hypertext/serialize.asm" as ser
import "hypertext/api.asm" as api

// High-level parse / serialize / dump
alias parse_utf8                = api.parse_utf8
alias parse_html                = api.parse_html
alias parse_fragment_utf8       = api.parse_fragment_utf8
alias serialize_html            = api.serialize_html
alias serialize_fragment_buf    = api.serialize_fragment
alias serialize_html_shadow     = api.serialize_html_shadow
alias serialize_fragment_shadow = api.serialize_fragment_shadow
alias dump_tree                 = api.dump_tree
alias serialize_html_cb         = api.serialize_html_cb
alias serialize_fragment_cb     = api.serialize_fragment_cb
alias dump_tree_cb              = api.dump_tree_cb

// Streaming serializer (Out struct with callback or fixed buffer)
alias serialize_node            = ser.serialize_node
alias serialize_fragment        = ser.serialize_fragment
alias dump_tree_out             = ser.dump_tree

// DOM core
alias doc_init                  = dom.init
alias doc_reset                 = dom.reset
alias doc_destroy               = dom.reset
alias doc_ensure_root           = dom.ensure_root
alias doc_root                  = api.doc_root
alias doc_doctype               = api.doc_doctype
alias doc_quirks_mode           = api.doc_quirks_mode
alias doc_node_count            = api.doc_node_count
alias doc_node                  = dom.node
alias doc_attr_at               = dom.attr_at
alias atom_str                  = dom.atom_str
alias intern_atom               = dom.intern_atom
alias intern_atom_lower         = dom.intern_atom_lower
alias str_ptr                   = dom.str_ptr
alias create_element            = dom.create_element
alias create_text               = dom.create_text
alias create_comment            = dom.create_comment
alias create_docfrag            = dom.create_docfrag
alias create_pi                 = dom.create_pi
alias create_doctype            = dom.create_doctype
alias template_content          = dom.template_content
alias attach_shadow             = dom.attach_shadow
alias shadow_root               = dom.shadow_root
alias shadow_flags              = dom.shadow_flags
alias shadow_host               = dom.shadow_host
alias doctype_extra             = dom.doctype_extra
alias append_child              = dom.append_child
alias insert_before             = dom.insert_before
alias remove_child              = dom.remove_child
alias parent_of                 = dom.parent_of
alias first_child_of            = dom.first_child_of
alias next_sibling_of           = dom.next_sibling_of
alias prev_sibling_of           = dom.prev_sibling_of
alias last_child_of             = dom.last_child_of
alias find_element              = dom.find_element
alias get_attr                  = dom.get_attr
alias get_attr_view             = api.get_attr_view
alias set_attr                  = dom.set_attr
alias set_attr_raw              = dom.set_attr_raw
alias remove_attr               = dom.remove_attr
alias node_text                 = api.node_text
alias set_text                  = dom.set_text
alias get_element_by_id         = dom.get_element_by_id
alias has_class                 = dom.has_class
alias clone_node                = dom.clone_node
alias text_content              = dom.text_content
alias set_inner_html            = api.set_inner_html
alias set_mutation_hooks        = dom.set_mutation_hooks

// Encoding
alias decode_to_doc             = enc.decode_to_doc
alias free_decoded              = enc.free_decoded
alias sniff_encoding            = enc.sniff
alias encoding_lookup           = tables.encoding_lookup
alias encoding_name             = tables.encoding_name

// Tokenizer
alias tokenizer_init            = tok.tok_init
alias tokenizer_destroy         = tok.tok_destroy
alias tokenizer_feed            = tok.tok_feed
alias tokenizer_feed_borrowed   = tok.tok_feed_borrowed
alias tokenizer_insert_input    = tok.tok_insert_input
alias tokenizer_end             = tok.tok_end
alias tokenizer_next            = tok.tok_next
alias tokenizer_set_state       = tok.tok_set_state
alias tokenizer_set_scripting   = tok.tok_set_scripting
alias tokenizer_set_borrow_chars = tok.tok_set_borrow_chars
alias tokenizer_set_error_cb    = tok.tok_set_error_cb

// Tree builder
alias parser_init               = tree.parser_init
alias parser_destroy            = tree.parser_destroy
alias parser_feed               = tree.parser_feed
alias parser_feed_borrowed      = tree.parser_feed_borrowed
alias parser_end                = tree.parser_end
alias parser_run                = tree.parser_run
alias parser_fragment_init      = tree.parser_fragment_init
alias parser_root_element       = tree.parser_root_element
alias parser_set_pause_on_script = tree.parser_set_pause_on_script
alias parser_script_node        = tree.parser_script_node
alias parser_insert_input       = tree.parser_insert_input
alias parser_set_max_depth      = tree.parser_set_max_depth
alias parser_set_allow_declarative_shadow_roots = tree.parser_set_allow_declarative_shadow_roots
alias parser_feed_borrowed_nocr = tree.parser_feed_borrowed_nocr
alias parser_set_error_cb       = tree.parser_set_error_cb
alias parser_set_encoding       = tree.parser_set_encoding
alias parser_detected_encoding  = tree.parser_detected_encoding

region rodata, align=16
	emit tables.rodata
	emit cjk.rodata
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
	emit cjk.text
	emit dom.text
	emit enc.text
	emit tok.text
	emit tree.text
	emit ser.text
	emit api.text
end
