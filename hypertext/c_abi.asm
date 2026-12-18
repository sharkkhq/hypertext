// hypertext/c_abi.asm — Freestanding C ABI Object Driver for Hypertext
// Bundles the complete Hypertext engine into a single relocatable ELF64 object
// (libhypertext.a / libhypertext.so) with zero libc calls, zero OS syscalls,
// zero heap allocations, and zero global mutable state.
//
// Public symbols are strictly STB_GLOBAL `ht_*` aliases into hypertext/lib.asm.

module_version 1, 0, 0

import "hypertext/lib.asm" as lib
import "hypertext/dom.asm" as dom
import "hypertext/encoding.asm" as enc
import "hypertext/tokenizer.asm" as tok

// High-level parse / serialize / tree dump
alias ht_parse_utf8            = lib.parse_utf8
alias ht_parse_html            = lib.parse_html
alias ht_parse_fragment_utf8   = lib.parse_fragment_utf8
alias ht_serialize_html        = lib.serialize_html
alias ht_serialize_fragment    = lib.serialize_fragment_buf
alias ht_serialize_html_shadow = lib.serialize_html_shadow
alias ht_serialize_fragment_shadow = lib.serialize_fragment_shadow
alias ht_dump_tree             = lib.dump_tree
alias ht_serialize_html_cb     = lib.serialize_html_cb
alias ht_serialize_fragment_cb = lib.serialize_fragment_cb
alias ht_dump_tree_cb          = lib.dump_tree_cb

// DOM core
alias ht_dom_init              = lib.doc_init
alias ht_dom_reset             = lib.doc_reset
alias ht_dom_destroy           = lib.doc_destroy
alias ht_dom_root              = lib.doc_root
alias ht_dom_doctype           = lib.doc_doctype
alias ht_dom_quirks_mode       = lib.doc_quirks_mode
alias ht_dom_node_count        = lib.doc_node_count
alias ht_dom_node              = lib.doc_node
alias ht_dom_attr_at           = lib.doc_attr_at
alias ht_dom_atom_str          = lib.atom_str
alias ht_dom_intern_atom       = lib.intern_atom
alias ht_dom_str_ptr           = lib.str_ptr
alias ht_dom_create_element    = lib.create_element
alias ht_dom_create_text       = lib.create_text
alias ht_dom_create_comment    = lib.create_comment
alias ht_dom_create_docfrag    = lib.create_docfrag
alias ht_dom_create_pi         = lib.create_pi
alias ht_dom_create_doctype    = lib.create_doctype
alias ht_dom_template_content  = lib.template_content
alias ht_dom_attach_shadow     = lib.attach_shadow
alias ht_dom_shadow_root       = lib.shadow_root
alias ht_dom_shadow_flags      = lib.shadow_flags
alias ht_dom_shadow_host       = lib.shadow_host
alias ht_dom_doctype_extra     = lib.doctype_extra
alias ht_dom_append_child      = lib.append_child
alias ht_dom_insert_before     = lib.insert_before
alias ht_dom_remove_child      = lib.remove_child
alias ht_dom_parent_of         = lib.parent_of
alias ht_dom_first_child_of    = lib.first_child_of
alias ht_dom_next_sibling_of   = lib.next_sibling_of
alias ht_dom_prev_sibling_of   = lib.prev_sibling_of
alias ht_dom_last_child_of     = lib.last_child_of
alias ht_dom_find_element      = lib.find_element
alias ht_dom_get_attr          = lib.get_attr_view
alias ht_dom_set_attr          = lib.set_attr
alias ht_dom_set_attr_raw      = lib.set_attr_raw
alias ht_dom_remove_attr       = lib.remove_attr
alias ht_dom_node_text         = lib.node_text
alias ht_dom_set_text          = lib.set_text
alias ht_dom_get_element_by_id = lib.get_element_by_id
alias ht_dom_has_class         = lib.has_class
alias ht_dom_clone_node        = lib.clone_node
alias ht_dom_text_content      = lib.text_content
alias ht_dom_set_inner_html    = lib.set_inner_html
alias ht_dom_set_mutation_hooks = lib.set_mutation_hooks

// Encoding
alias ht_decode_to_doc         = enc.decode_to_doc
alias ht_free_decoded          = enc.free_decoded
alias ht_enc_lookup            = lib.encoding_lookup
alias ht_enc_name              = lib.encoding_name
alias ht_enc_sniff             = lib.sniff_encoding

// Tokenizer
alias ht_tok_init              = lib.tokenizer_init
alias ht_tok_destroy           = lib.tokenizer_destroy
alias ht_tok_feed              = lib.tokenizer_feed
alias ht_tok_insert_input      = lib.tokenizer_insert_input
alias ht_tok_end               = lib.tokenizer_end
alias ht_tok_set_state         = lib.tokenizer_set_state
alias ht_tok_set_cdata_allowed = tok.tok_set_cdata_allowed
alias ht_tok_set_last_start    = tok.tok_set_last_start
alias ht_tok_set_scripting     = lib.tokenizer_set_scripting
alias ht_tok_set_error_cb      = lib.tokenizer_set_error_cb
alias ht_tok_next              = lib.tokenizer_next

// Streaming tree builder
alias ht_tree_init             = lib.parser_init
alias ht_tree_destroy          = lib.parser_destroy
alias ht_tree_feed             = lib.parser_feed
alias ht_tree_end              = lib.parser_end
alias ht_tree_run              = lib.parser_run
alias ht_tree_fragment_init    = lib.parser_fragment_init
alias ht_tree_root             = lib.parser_root_element
alias ht_tree_set_pause_on_script = lib.parser_set_pause_on_script
alias ht_tree_script_node      = lib.parser_script_node
alias ht_tree_insert_input     = lib.parser_insert_input
alias ht_tree_set_max_depth    = lib.parser_set_max_depth
alias ht_tree_set_allow_declarative_shadow_roots = lib.parser_set_allow_declarative_shadow_roots
alias ht_tree_set_error_cb     = lib.parser_set_error_cb
alias ht_tree_set_encoding     = lib.parser_set_encoding
alias ht_tree_detected_encoding = lib.parser_detected_encoding

// Low-level DOM field accessors (take *const DomNode)
alias ht_dom_node_kind         = dom.node_kind
alias ht_dom_node_ns           = dom.node_ns
alias ht_dom_node_name_atom    = dom.node_name_atom
alias ht_dom_node_attr_count   = dom.node_attr_count

export ht_parse_utf8, function
export ht_parse_html, function
export ht_parse_fragment_utf8, function
export ht_serialize_html, function
export ht_serialize_fragment, function
export ht_serialize_html_shadow, function
export ht_serialize_fragment_shadow, function
export ht_dump_tree, function
export ht_serialize_html_cb, function
export ht_serialize_fragment_cb, function
export ht_dump_tree_cb, function
export ht_dom_init, function
export ht_dom_reset, function
export ht_dom_destroy, function
export ht_dom_root, function
export ht_dom_doctype, function
export ht_dom_quirks_mode, function
export ht_dom_node_count, function
export ht_dom_node, function
export ht_dom_attr_at, function
export ht_dom_atom_str, function
export ht_dom_intern_atom, function
export ht_dom_str_ptr, function
export ht_dom_create_element, function
export ht_dom_create_text, function
export ht_dom_create_comment, function
export ht_dom_create_docfrag, function
export ht_dom_create_pi, function
export ht_dom_create_doctype, function
export ht_dom_template_content, function
export ht_dom_attach_shadow, function
export ht_dom_shadow_root, function
export ht_dom_shadow_flags, function
export ht_dom_shadow_host, function
export ht_dom_doctype_extra, function
export ht_dom_append_child, function
export ht_dom_insert_before, function
export ht_dom_remove_child, function
export ht_dom_parent_of, function
export ht_dom_first_child_of, function
export ht_dom_next_sibling_of, function
export ht_dom_prev_sibling_of, function
export ht_dom_last_child_of, function
export ht_dom_find_element, function
export ht_dom_get_attr, function
export ht_dom_set_attr, function
export ht_dom_set_attr_raw, function
export ht_dom_remove_attr, function
export ht_dom_node_text, function
export ht_dom_set_text, function
export ht_dom_get_element_by_id, function
export ht_dom_has_class, function
export ht_dom_clone_node, function
export ht_dom_text_content, function
export ht_dom_set_inner_html, function
export ht_dom_set_mutation_hooks, function
export ht_dom_node_kind, function
export ht_dom_node_ns, function
export ht_dom_node_name_atom, function
export ht_dom_node_attr_count, function
export ht_decode_to_doc, function
export ht_free_decoded, function
export ht_enc_lookup, function
export ht_enc_name, function
export ht_enc_sniff, function
export ht_tok_init, function
export ht_tok_destroy, function
export ht_tok_feed, function
export ht_tok_insert_input, function
export ht_tok_end, function
export ht_tok_set_state, function
export ht_tok_set_cdata_allowed, function
export ht_tok_set_last_start, function
export ht_tok_set_scripting, function
export ht_tok_set_error_cb, function
export ht_tok_next, function
export ht_tree_init, function
export ht_tree_destroy, function
export ht_tree_feed, function
export ht_tree_end, function
export ht_tree_run, function
export ht_tree_fragment_init, function
export ht_tree_root, function
export ht_tree_set_pause_on_script, function
export ht_tree_script_node, function
export ht_tree_insert_input, function
export ht_tree_set_max_depth, function
export ht_tree_set_allow_declarative_shadow_roots, function
export ht_tree_set_error_cb, function
export ht_tree_set_encoding, function
export ht_tree_detected_encoding, function

region rodata, alloc, align=16
	emit lib.rodata
end

region text, alloc, exec, align=16
	emit lib.text
end
