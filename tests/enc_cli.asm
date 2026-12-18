// tests/enc_cli.asm — Batch encoding sniffing driver (stdin framed records -> stdout framed names)
// Protocol: repeated [u32 lum(le) data_len][data bytes]; terminator len = 0xFFFFFFFF -> exit 0.
// Response: [u32 name_len][name bytes] per record.

import "std/host_exe.asm" as host
import "std/os/vm.asm" as osvm
import "std/os/io.asm" as osio
import "std/os/proc.asm" as osproc
import "std/mem.asm" as mem
import "hypertext/rt.asm" as rt
import "hypertext/scan.asm" as scan
import "hypertext/tables.asm" as tables
import "hypertext/cjk_tables.asm" as cjk
import "hypertext/dom.asm" as dom
import "hypertext/encoding.asm" as enc

org host.ORG_BASE
emit host.header_wx(entry=host._start, text_end=text_end, mem_end=mem_end)
emit host.start_main(entry_fn=main)

contract read_full
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.lr, flags
	stack_max 64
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
read_full:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, r0 @ abi.ret0
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2
		let val @ abi.t0
		frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
			sv0 := a0
			sv1 := a1
			sv2 = 0
			while sv1 >u 0 do
				a0 = 0
				a1 := sv0
				a2 := sv1
				invoke osio.read
				if r0 <=s 0 then
					break
				end
				val := r0
				sv0 += val
				sv1 -= val
				sv2 += val
			end
			r0 := sv2
		end
		ret
	end

align 4
main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, r1 @ abi.ret1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3
		let val @ abi.t0, tmp @ abi.t1
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, align 16
			// Allocate 2 MiB + 16 bytes scratch buffer
			movi @a0, 2097152
			a0 += 16
			invoke osvm.alloc_rw
			sv0 := r0
			if sv0 == 0 then
				movi @a0, 1
				invoke osproc.exit
				goto .done
			end
			.loop:
			// Read 4-byte length header
			a0 := sv0
			movi @a1, 4
			invoke read_full
			if r0 ~= 4 then
				goto .finish
			end
			val = mem32[sv0]
			sv1 := val
			movi @tmp, 4294967295
			if sv1 == tmp then
				goto .finish
			end
			movi @tmp, 2000000
			if sv1 >u tmp then
				goto .finish
			end
			// Read payload
			a0 := sv0
			a0 += 16
			a1 := sv1
			invoke read_full
			if r0 ~= sv1 then
				goto .finish
			end
			// enc.sniff(0 as *doc, buf, len, 0)
			a0 = 0
			a1 := sv0
			a1 += 16
			a2 := sv1
			a3 = 0
			invoke enc.sniff
			sv2 := r0
			// tables.encoding_name(enc_id)
			a0 := sv2
			invoke tables.encoding_name
			sv2 := r0
			sv3 := r1
			// Write [u32 name_len][name]
			val := sv3
			mem32[sv0] = val:32
			a0 = 1
			a1 := sv0
			movi @a2, 4
			invoke osio.write_all
			a0 = 1
			a1 := sv2
			a2 := sv3
			invoke osio.write_all
			goto .loop
			.finish:
			// Terminate response stream with u32 0xFFFFFFFF sentinel
			movi @val, 4294967295
			mem32[sv0] = val:32
			a0 = 1
			a1 := sv0
			movi @a2, 4
			invoke osio.write_all
			movi @a0, 0
			invoke osproc.exit
			.done:
		end
		ret
	end

emit tables.rodata
emit cjk.rodata
emit tables.text
emit cjk.text
emit scan.text
emit rt.text
emit mem.text
emit dom.text
emit enc.text
emit enc.rodata
emit osvm.text
emit osio.text
emit osproc.text

align host.PAGE_SIZE
text_end:
mem_end:
emit host.footer
