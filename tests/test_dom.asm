// tests/test_dom.asm — Dual-arch runtime smoke test for hypertext/dom.asm
// Exits 0 on pass, or a nonzero failure code.

import "std/host_exe.asm" as host
import "std/os/vm.asm" as osvm
import "std/os/proc.asm" as osproc
import "std/mem.asm" as mem
import "hypertext/rt.asm" as rt
import "hypertext/tables.asm" as tables
import "hypertext/dom.asm" as dom

org host.ORG_BASE
emit host.header_wx(entry=host._start, text_end=text_end, mem_end=mem_end)
emit host.start_main(entry_fn=main)

contract test_alloc
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract test_free
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract main
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, abi.lr, flags
	stack_max 128
	stack_net 0
end

align 4
test_alloc:
	do
		let ctx @ abi.arg0, sz @ abi.arg1, r0 @ abi.ret0
		frame save abi.lr, align 16
			ctx := sz
			invoke osvm.alloc_rw
		end
		ret
	end

align 4
test_free:
	do
		let ctx @ abi.arg0, ptr @ abi.arg1, sz @ abi.arg2
		frame save abi.lr, align 16
			ctx := ptr
			ptr := sz
			invoke osvm.free
		end
		ret
	end

align 4
main:
	do
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0, r1 @ abi.ret1
		let val @ abi.t0, tmp @ abi.t1
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, locals(doc_p: u64, el_p: u64, text_n: u64), align 16
			// Allocate Doc storage
			movi @a0, 1024
			invoke osvm.alloc_rw
			sv0 := r0
			if sv0 == 0 then
				movi @a0, 10
				invoke osproc.exit
				goto .done
			end
			// dom.init(doc, test_alloc, test_free, 0)
			a0 := sv0
			addr.near @a1, test_alloc
			addr.near @a2, test_free
			movi @a3, 0
			invoke dom.init
			if r0 ~= 0 then
				movi @a0, 11
				invoke osproc.exit
				goto .done
			end
			// root node must be 1
			a0 := sv0
			movi @a1, 1
			invoke dom.node
			if r0 == 0 then
				movi @a0, 12
				invoke osproc.exit
				goto .done
			end
			// intern_atom("div", 3) == 38 (ATOM_DIV)
			a0 := sv0
			addr.near @a1, bytes_div
			movi @a2, 3
			invoke dom.intern_atom
			movi @tmp, 38
			if r0 ~= tmp then
				movi @a0, 13
				invoke osproc.exit
				goto .done
			end
			// intern_atom("linearGradient", 14) must be dynamic and case-preserved
			a0 := sv0
			addr.near @a1, bytes_lg
			movi @a2, 14
			invoke dom.intern_atom
			if r0 == 0 then
				movi @a0, 14
				invoke osproc.exit
				goto .done
			end
			movi @tmp, 465
			if r0 <=u tmp then
				movi @a0, 15
				invoke osproc.exit
				goto .done
			end
			sv1 := r0
			// Verify atom_str returns exact camelCase "linearGradient"
			a0 := sv0
			a1 := sv1
			invoke dom.atom_str
			sv2 := r0
			sv3 := r1
			if sv3 ~= 14 then
				movi @a0, 16
				invoke osproc.exit
				goto .done
			end
			addr.near @a0, bytes_lg
			a1 := sv2
			movi @a2, 14
			invoke mem.eq
			if r0 == 0 then
				movi @a0, 17
				invoke osproc.exit
				goto .done
			end
			// create_element(doc, NS_HTML=0, ATOM_DIV=38)
			a0 := sv0
			movi @a1, 0
			movi @a2, 38
			invoke dom.create_element
			if r0 == 0 then
				movi @a0, 18
				invoke osproc.exit
				goto .done
			end
			sv2 := r0
			// set_attr(el, ATOM_ID=303, ns=0, "main", 4)
			a0 := sv0
			a1 := sv2
			movi @a2, 303
			movi @a3, 0
			addr.near @a4, bytes_main
			movi @a5, 4
			invoke dom.set_attr
			if r0 == 0 then
				movi @a0, 19
				invoke osproc.exit
				goto .done
			end
			// append text "Hel"
			a0 := sv0
			a1 := sv2
			movi @a2, 0
			addr.near @a3, bytes_hel
			movi @a4, 3
			invoke dom.tb_insert_text
			sv3 := r0
			if sv3 == 0 then
				movi @a0, 20
				invoke osproc.exit
				goto .done
			end
			// append text "lo" (must coalesce into sv3)
			a0 := sv0
			a1 := sv2
			movi @a2, 0
			addr.near @a3, bytes_lo
			movi @a4, 2
			invoke dom.tb_insert_text
			if r0 ~= sv3 then
				movi @a0, 21
				invoke osproc.exit
				goto .done
			end
			// check text node len == 5 and content "Hello"
			a0 := sv0
			a1 := sv3
			invoke dom.node
			if r0 == 0 then
				movi @a0, 22
				invoke osproc.exit
				goto .done
			end
			sv1 := r0
			val = mem32[sv1 + 24]
			if val ~= 5 then
				movi @a0, 23
				invoke osproc.exit
				goto .done
			end
			a0 := sv0
			a1 = mem32[sv1 + 20]
			invoke dom.str_ptr
			a1 := r0
			addr.near @a0, bytes_hello
			movi @a2, 5
			invoke mem.eq
			if r0 == 0 then
				movi @a0, 24
				invoke osproc.exit
				goto .done
			end
			// check element first_child == sv3
			a0 := sv0
			a1 := sv2
			invoke dom.first_child_of
			if r0 ~= sv3 then
				movi @a0, 25
				invoke osproc.exit
				goto .done
			end
			// reset and free doc
			a0 := sv0
			invoke dom.reset
			a0 := sv0
			movi @a1, 1024
			invoke osvm.free
			movi @a0, 0
			invoke osproc.exit
			.done:
		end
		ret
	end

align 8
bytes_div:   byte "div"
bytes_lg:    byte "linearGradient"
bytes_main:  byte "main"
bytes_hel:   byte "Hel"
bytes_lo:    byte "lo"
bytes_hello: byte "Hello"

emit tables.rodata
emit tables.text
emit rt.text
emit mem.text
emit dom.text
emit osvm.text
emit osproc.text

align host.PAGE_SIZE
text_end:
mem_end:
emit host.footer
