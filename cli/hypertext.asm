// cli/hypertext.asm — Hypertext Standalone Cross-OS CLI
// Commands: parse, tree, tokenize, fragment, bench
// Freestanding executable: uses only std/os + hypertext engine; no libc.

import "std/host_exe.asm" as host
import "std/os/io.asm" as io
import "std/os/fs.asm" as osfs
import "std/os/vm.asm" as vm
import "std/os/time.asm" as otime
import "std/fmt.asm" as fmt
import "hypertext/lib.asm" as ht

org host.ORG_BASE
emit host.header_wx(entry=host._start, text_end=text_end, mem_end=mem_end)
emit host.start_main(entry_fn=main)

// ============================================================================
// contracts
// ============================================================================

contract _cli_alloc
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _cli_free
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _out
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _err
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _print_u64
	inputs    abi.arg0
	outputs   none
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _udiv
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract _cstr_len
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract _streq
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract _match_prefix
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract _read_input
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0, abi.ret1
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _emit_result
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _cmd_parse
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _cmd_fragment
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _cmd_tokenize
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _print_token
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract _cmd_bench
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

contract main
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, abi.syscall_clobbers, flags
	stack_net 0
end

// ============================================================================
// allocation hooks (with optional live-byte counter at ctx != 0)
// ============================================================================

align 4
_cli_alloc:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let r0 @ abi.ret0, t0 @ abi.t0
		let sv0 @ abi.s0, sv1 @ abi.s1
		frame save abi.lr, abi.s0, abi.s1, align 16
			sv0 := a0
			sv1 := a1
			a0 := sv1
			invoke vm.alloc_rw
			if r0 ~= 0 then
				if sv0 ~= 0 then
					t0 = mem64[sv0]
					t0 += sv1
					mem64[sv0] = t0
				end
			end
		end
		ret
	end

align 4
_cli_free:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, align 16
			if a0 ~= 0 then
				if a1 ~= 0 then
					t0 = mem64[a0]
					t1 := a2
					if t0 >u t1 then
						t0 -= t1
					else
						t0 = 0
					end
					mem64[a0] = t0
				end
			end
			if a1 ~= 0 then
				a0 := a1
				a1 := a2
				invoke vm.free
			end
			r0 = 0
		end
		ret
	end

// ============================================================================
// small utilities
// ============================================================================

align 4
_out:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		frame save abi.lr, align 16
			a2 := a1
			a1 := a0
			a0 = 1
			invoke io.write_all
		end
		ret
	end

align 4
_err:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		frame save abi.lr, align 16
			a2 := a1
			a1 := a0
			a0 = 2
			invoke io.write_all
		end
		ret
	end

align 4
_print_u64:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, t0 @ abi.t0
		frame save abi.lr, locals(buf: u8[32]), align 16
			a2 := a0
			addr_stack @a0, frame.buf
			a1 = 32
			invoke fmt.u64_dec
			t0 := r0
			a0 = 1
			addr_stack @a1, frame.buf
			a2 := t0
			invoke io.write_all
		end
		ret
	end

align 4
_udiv:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let r0 @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
		t0 := a0
		t1 := a1
		if_arch x86
			mov rax, @t0
			xor edx, edx
			div @t1
			mov @t0, rax
		elseif_arch aarch64
			udiv @t0, @t0, @t1
		end
		r0 := t0
		ret
	end

align 4
_cstr_len:
	do
		let a0 @ abi.arg0, r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1
		t0 := a0
		r0 = 0
		t1 = mem8[t0]
		while t1 ~= 0 do
			t0 += 1
			r0 += 1
			t1 = mem8[t0]
		end
		ret
	end

align 4
_streq:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1
		let a3 @ abi.arg3
		frame save abi.s0, abi.s1, align 16
			sv0 := a0
			sv1 := a1
			t0 = 0
			while t0 <u a2 do
				t1 = sv0
				t1 += t0
				t1 = mem8[t1]
				a3 = sv1
				a3 += t0
				a3 = mem8[a3]
				if t1 ~= a3 then
					r0 = 0
					goto .streq_done
				end
				t0 += 1
			end
			t1 = sv0
			t1 += a2
			t1 = mem8[t1]
			if t1 == 0 then
				r0 = 1
			else
				r0 = 0
			end
			.streq_done:
		end
		ret
	end

align 4
_match_prefix:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
		let sv1 @ abi.s1
		let a3 @ abi.arg3
		frame save abi.s1, align 16
			sv1 := a1
			t0 = 0
			while t0 <u a2 do
				t1 = a0
				t1 += t0
				t1 = mem8[t1]
				a3 = sv1
				a3 += t0
				a3 = mem8[a3]
				if t1 ~= a3 then
					r0 = 0
					goto .mp_done
				end
				t0 += 1
			end
			r0 = 1
			.mp_done:
		end
		ret
	end

// ============================================================================
// input: read file path or stdin ("-" / null) into page-allocated buffer
// returns (ptr, len); *out_cap = allocation size; (0,0) on error
// ============================================================================

align 4
_read_input:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(fd: u64, is_file_fd: u64), align 16
			sv0 := a0
			sv1 := a1
			sv2 = 0
			sv3 = 0
			sv4 = 0
			t0 = 0
			mem64[stack + frame.fd] = t0
			mem64[stack + frame.is_file_fd] = t0
			// stdin if path == 0 or path == "-"
			if sv0 == 0 then
				goto .ri_stdin
			end
			t0 = mem8[sv0]
			if t0 ~= '-' then
				goto .ri_file
			end
			t0 = mem8[sv0 + 1]
			if t0 == 0 then
				goto .ri_stdin
			end
			.ri_file:
			a0 := sv0
			invoke osfs.file_size
			if r0 <s 0 then
				goto .ri_fail
			end
			if r0 == 0 then
				goto .ri_file_stream
			end
			sv3 := r0
			sv3 += 1
			if sv3 == 0 then
				goto .ri_fail
			end
			a0 := sv3
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .ri_fail
			end
			sv2 := r0
			a0 := sv0
			a1 := sv2
			a2 := sv3
			invoke osfs.read_file_buf
			if r0 <s 0 then
				goto .ri_free_fail
			end
			sv4 := r0
			mem64[sv1] = sv3
			r0 := sv2
			r1 := sv4
			goto .ri_done
			.ri_file_stream:
			a0 := sv0
			invoke osfs.open_ro
			if r0 <s 0 then
				goto .ri_fail
			end
			mem64[stack + frame.fd] = r0
			t0 = 1
			mem64[stack + frame.is_file_fd] = t0
			goto .ri_stream
			.ri_stdin:
			t0 = 0
			mem64[stack + frame.fd] = t0
			mem64[stack + frame.is_file_fd] = t0
			.ri_stream:
			movi @sv3, 65536
			a0 := sv3
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .ri_free_fail
			end
			sv2 := r0
			sv4 = 0
			.ri_stream_loop:
			if sv4 >=u sv3 then
				t0 := sv3
				t0 += t0
				if t0 == 0 then
					goto .ri_free_fail
				end
				a0 := sv2
				a1 := sv3
				a2 := t0
				invoke vm.remap
				if r0 == 0 then
					goto .ri_free_fail
				end
				sv2 := r0
				t0 := sv3
				t0 += t0
				sv3 := t0
			end
			a0 = mem64[stack + frame.fd]
			a1 := sv2
			a1 += sv4
			a2 := sv3
			a2 -= sv4
			t0 = mem64[stack + frame.is_file_fd]
			if t0 ~= 0 then
				invoke osfs.read
			else
				invoke io.read
			end
			if r0 <s 0 then
				goto .ri_free_fail
			end
			if r0 == 0 then
				goto .ri_stream_eof
			end
			sv4 += r0
			goto .ri_stream_loop
			.ri_stream_eof:
			t0 = mem64[stack + frame.is_file_fd]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.fd]
				invoke osfs.close
			end
			mem64[sv1] = sv3
			r0 := sv2
			r1 := sv4
			goto .ri_done
			.ri_free_fail:
			t0 = mem64[stack + frame.is_file_fd]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.fd]
				invoke osfs.close
			end
			if sv2 ~= 0 then
				a0 := sv2
				a1 := sv3
				invoke vm.free
			end
			.ri_fail:
			if sv1 ~= 0 then
				t0 = 0
				mem64[sv1] = t0
			end
			r0 = 0
			r1 = 0
			.ri_done:
		end
		ret
	end

// ============================================================================
// emit result buffer: mode 0 serialize_html, 1 dump_tree, 2 serialize_fragment
// ============================================================================

align 4
_emit_result:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let a4 @ abi.arg4
		let r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(buf: u64, cap: u64, result: u64), align 16
			sv0 := a0
			sv1 := a1
			sv2 := a2
			sv3 := a3
			t0 = 0
			mem64[stack + frame.buf] = t0
			t0 = 0
			mem64[stack + frame.cap] = t0
			t0 = 0
			mem64[stack + frame.result] = t0
			// measure required length
			if sv2 == 0 then
				a0 := sv0
				a1 := sv1
				a2 = 0
				a3 = 0
				a4 := sv3
				invoke ht.serialize_html
			elseif sv2 == 1 then
				a0 := sv0
				a1 := sv1
				a2 = 0
				a3 = 0
				invoke ht.dump_tree
			else
				a0 := sv0
				a1 := sv1
				a2 = 0
				a3 = 0
				a4 := sv3
				invoke ht.serialize_fragment_buf
			end
			sv4 := r0
			t0 := sv4
			t0 += 1
			if t0 == 0 then
				goto .er_fail
			end
			mem64[stack + frame.cap] = t0
			a0 := t0
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .er_fail
			end
			mem64[stack + frame.buf] = r0
			// render into buffer
			if sv2 == 0 then
				a2 = mem64[stack + frame.buf]
				a0 := sv0
				a1 := sv1
				a3 = mem64[stack + frame.cap]
				a4 := sv3
				invoke ht.serialize_html
			elseif sv2 == 1 then
				a2 = mem64[stack + frame.buf]
				a0 := sv0
				a1 := sv1
				a3 = mem64[stack + frame.cap]
				invoke ht.dump_tree
			else
				a2 = mem64[stack + frame.buf]
				a0 := sv0
				a1 := sv1
				a3 = mem64[stack + frame.cap]
				a4 := sv3
				invoke ht.serialize_fragment_buf
			end
			// write stdout
			a0 = 1
			a1 = mem64[stack + frame.buf]
			a2 := sv4
			invoke io.write_all
			if r0 <s 0 then
				t0 = 1
				mem64[stack + frame.result] = t0
			end
			// free output buffer
			a0 = mem64[stack + frame.buf]
			a1 = mem64[stack + frame.cap]
			invoke vm.free
			goto .er_finish
			.er_fail:
			t0 = 1
			mem64[stack + frame.result] = t0
			t0 = mem64[stack + frame.buf]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.buf]
				a1 = mem64[stack + frame.cap]
				invoke vm.free
			end
			.er_finish:
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// parse / tree command
// ============================================================================

align 4
_cmd_parse:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, locals(docp: u64, inptr: u64, inlen: u64, incap: u64, docok: u64, result: u64), align 16
			sv0 := a0
			sv1 := a1
			sv2 := a2
			t0 = 0
			mem64[stack + frame.docp] = t0
			t0 = 0
			mem64[stack + frame.inptr] = t0
			t0 = 0
			mem64[stack + frame.inlen] = t0
			t0 = 0
			mem64[stack + frame.incap] = t0
			t0 = 0
			mem64[stack + frame.docok] = t0
			t0 = 1
			mem64[stack + frame.result] = t0
			a0 = 1024
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .cp_done
			end
			mem64[stack + frame.docp] = r0
			sv3 := r0
			a0 := sv3
			addr.near @a1, _cli_alloc
			addr.near @a2, _cli_free
			a3 = 0
			invoke ht.doc_init
			if r0 ~= 0 then
				goto .cp_done
			end
			t0 = 1
			mem64[stack + frame.docok] = t0
			// read input
			addr_stack @a1, frame.incap
			a0 := sv0
			invoke _read_input
			if r0 == 0 then
				addr.near @a0, lit_err_read
				a1 = 28
				invoke _err
				goto .cp_done
			end
			mem64[stack + frame.inptr] = r0
			mem64[stack + frame.inlen] = r1
			// parse with WHATWG encoding sniff
			a1 = mem64[stack + frame.inptr]
			a2 = mem64[stack + frame.inlen]
			a0 := sv3
			a3 = 0
			a4 := sv1
			invoke ht.parse_html
			if r0 == 0 then
				goto .cp_done
			end
			// emit full document result (root=0)
			a0 := sv3
			a1 = 0
			a2 := sv2
			a3 := sv1
			invoke _emit_result
			mem64[stack + frame.result] = r0
			.cp_done:
			// cleanup input
			t0 = mem64[stack + frame.inptr]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.inptr]
				a1 = mem64[stack + frame.incap]
				invoke vm.free
			end
			t0 = mem64[stack + frame.docok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				invoke ht.doc_reset
			end
			t0 = mem64[stack + frame.docp]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				a1 = 1024
				invoke vm.free
			end
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// fragment command: context path [--no-script]
// ============================================================================

align 4
_cmd_fragment:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(tagptr: u64, taglen: u64, ns: u64, atom: u64, docp: u64, inptr: u64, inlen: u64, incap: u64, docok: u64, result: u64, lbuf: u8[128]), align 16
			sv0 := a0
			sv1 := a1
			sv2 := a2
			t0 = 0
			mem64[stack + frame.docp] = t0
			t0 = 0
			mem64[stack + frame.inptr] = t0
			t0 = 0
			mem64[stack + frame.incap] = t0
			t0 = 0
			mem64[stack + frame.docok] = t0
			t0 = 1
			mem64[stack + frame.result] = t0
			a0 := sv0
			invoke _cstr_len
			sv3 := r0
			mem64[stack + frame.tagptr] = sv0
			mem64[stack + frame.taglen] = sv3
			t0 = 0
			mem64[stack + frame.ns] = t0
			if sv3 >=u 4 then
				a0 := sv0
				addr.near @a1, lit_svg_colon
				a2 = 4
				invoke _match_prefix
				if r0 ~= 0 then
					t0 = 1
					mem64[stack + frame.ns] = t0
					t0 := sv0
					t0 += 4
					mem64[stack + frame.tagptr] = t0
					t0 := sv3
					t0 -= 4
					mem64[stack + frame.taglen] = t0
				end
			end
			t0 = mem64[stack + frame.ns]
			if t0 == 0 then
				t0 = mem64[stack + frame.taglen]
				if t0 >=u 5 then
					a0 := sv0
					addr.near @a1, lit_math_colon
					a2 = 5
					invoke _match_prefix
					if r0 ~= 0 then
						t0 = 2
						mem64[stack + frame.ns] = t0
						t0 := sv0
						t0 += 5
						mem64[stack + frame.tagptr] = t0
						t0 := sv3
						t0 -= 5
						mem64[stack + frame.taglen] = t0
					end
				end
			end
			a0 = 1024
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .cf_done
			end
			mem64[stack + frame.docp] = r0
			sv4 := r0
			a0 := sv4
			addr.near @a1, _cli_alloc
			addr.near @a2, _cli_free
			a3 = 0
			invoke ht.doc_init
			if r0 ~= 0 then
				goto .cf_done
			end
			t0 = 1
			mem64[stack + frame.docok] = t0
			// ASCII-lowercase HTML namespace context tag names (<= 128 bytes)
			t0 = mem64[stack + frame.ns]
			if t0 == 0 then
				t1 = mem64[stack + frame.taglen]
				if t1 >u 0 then
					if t1 <=u 128 then
						sv3 = mem64[stack + frame.tagptr]
						addr_stack @a0, frame.lbuf
						t0 = 0
						while t0 <u t1 do
							a2 := sv3
							a2 += t0
							a1 = mem8[a2]
							if a1 >=u 'A' then
								if a1 <=u 'Z' then
									a1 += 32
								end
							end
							a2 := a0
							a2 += t0
							mem8[a2] = a1
							t0 += 1
						end
						mem64[stack + frame.tagptr] = a0
					end
				end
			end
			a2 = mem64[stack + frame.taglen]
			a1 = mem64[stack + frame.tagptr]
			a0 := sv4
			invoke ht.intern_atom
			if r0 == 0 then
				goto .cf_done
			end
			mem64[stack + frame.atom] = r0
			addr_stack @a1, frame.incap
			a0 := sv1
			invoke _read_input
			if r0 == 0 then
				addr.near @a0, lit_err_read
				a1 = 28
				invoke _err
				goto .cf_done
			end
			mem64[stack + frame.inptr] = r0
			mem64[stack + frame.inlen] = r1
			a4 = mem64[stack + frame.inlen]
			a3 = mem64[stack + frame.inptr]
			a2 = mem64[stack + frame.atom]
			a1 = mem64[stack + frame.ns]
			a5 := sv2
			a0 := sv4
			invoke ht.parse_fragment_utf8
			if r0 == 0 then
				goto .cf_done
			end
			sv3 := r0
			a0 := sv4
			a1 := sv3
			a2 = 2
			a3 := sv2
			invoke _emit_result
			mem64[stack + frame.result] = r0
			.cf_done:
			t0 = mem64[stack + frame.inptr]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.inptr]
				a1 = mem64[stack + frame.incap]
				invoke vm.free
			end
			t0 = mem64[stack + frame.docok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				invoke ht.doc_reset
			end
			t0 = mem64[stack + frame.docp]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				a1 = 1024
				invoke vm.free
			end
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// tokenize output
// ============================================================================

align 4
_print_token:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, align 16
			sv0 := a0
			sv1 := a1
			t0 = mem32[sv1]
			match t0
				when 0 then
					addr.near @a0, lit_eof
					a1 = 4
					invoke _out
					goto .pt_done
				when 1 then
					addr.near @a0, lit_start
					a1 = 6
					invoke _out
					a1 = mem32[sv1 + 8]
					a0 := sv0
					invoke ht.atom_str
					a0 := r0
					a1 := r1
					invoke _out
					sv2 = mem32[sv1 + 24]
					sv4 = mem64[sv1 + 16]
					while sv2 >u 0 do
						addr.near @a0, lit_space
						a1 = 1
						invoke _out
						a0 := sv0
						a1 = mem16[sv4]
						invoke ht.atom_str
						a0 := r0
						a1 := r1
						invoke _out
						addr.near @a0, lit_eq_quote
						a1 = 2
						invoke _out
						a1 = mem32[sv4 + 8]
						if a1 ~= 0 then
							a0 := sv0
							a1 = mem32[sv4 + 4]
							invoke ht.str_ptr
							a0 := r0
							a1 = mem32[sv4 + 8]
							invoke _out
						end
						addr.near @a0, lit_quote
						a1 = 1
						invoke _out
						sv4 += 16
						sv2 -= 1
					end
					addr.near @a0, lit_nl
					a1 = 1
					invoke _out
					goto .pt_done
				when 2 then
					addr.near @a0, lit_end
					a1 = 4
					invoke _out
					a1 = mem32[sv1 + 8]
					a0 := sv0
					invoke ht.atom_str
					a0 := r0
					a1 := r1
					invoke _out
					addr.near @a0, lit_nl
					a1 = 1
					invoke _out
					goto .pt_done
				when 3 then
					addr.near @a0, lit_comment_q
					a1 = 9
					invoke _out
					a1 = mem32[sv1 + 80]
					if a1 ~= 0 then
						a0 := sv0
						a1 = mem32[sv1 + 76]
						invoke ht.str_ptr
						a0 := r0
						a1 = mem32[sv1 + 80]
						invoke _out
					end
					addr.near @a0, lit_quote_nl
					a1 = 2
					invoke _out
					goto .pt_done
				when 4 then
					addr.near @a0, lit_doctype_q
					a1 = 9
					invoke _out
					a1 = mem32[sv1 + 48]
					if a1 ~= 0 then
						a0 := sv0
						a1 = mem32[sv1 + 44]
						invoke ht.str_ptr
						a0 := r0
						a1 = mem32[sv1 + 48]
						invoke _out
					end
					addr.near @a0, lit_quote_nl
					a1 = 2
					invoke _out
					goto .pt_done
				when 5 then
					addr.near @a0, lit_text_q
					a1 = 6
					invoke _out
					a1 = mem32[sv1 + 80]
					if a1 ~= 0 then
						a0 := sv0
						a1 = mem32[sv1 + 76]
						invoke ht.str_ptr
						a0 := r0
						a1 = mem32[sv1 + 80]
						invoke _out
					end
					addr.near @a0, lit_quote_nl
					a1 = 2
					invoke _out
					goto .pt_done
				when 6 then
					addr.near @a0, lit_pi_q
					a1 = 4
					invoke _out
					a1 = mem32[sv1 + 72]
					if a1 ~= 0 then
						a0 := sv0
						a1 = mem32[sv1 + 68]
						invoke ht.str_ptr
						a0 := r0
						a1 = mem32[sv1 + 72]
						invoke _out
					end
					addr.near @a0, lit_quote_sp_q
					a1 = 3
					invoke _out
					a1 = mem32[sv1 + 80]
					if a1 ~= 0 then
						a0 := sv0
						a1 = mem32[sv1 + 76]
						invoke ht.str_ptr
						a0 := r0
						a1 = mem32[sv1 + 80]
						invoke _out
					end
					addr.near @a0, lit_quote_nl
					a1 = 2
					invoke _out
					goto .pt_done
			end
			.pt_done:
			r0 = 0
		end
		ret
	end

align 4
_cmd_tokenize:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(path: u64, script: u64, docp: u64, tokp: u64, inptr: u64, inlen: u64, incap: u64, docok: u64, tokok: u64, diok: u64, result: u64, di: u8[32]), align 16
			mem64[stack + frame.path] = a0
			mem64[stack + frame.script] = a1
			t0 = 0
			mem64[stack + frame.docp] = t0
			mem64[stack + frame.tokp] = t0
			mem64[stack + frame.inptr] = t0
			mem64[stack + frame.incap] = t0
			mem64[stack + frame.docok] = t0
			mem64[stack + frame.tokok] = t0
			mem64[stack + frame.diok] = t0
			t0 = 1
			mem64[stack + frame.result] = t0
			a0 = 1024
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .ct_done
			end
			mem64[stack + frame.docp] = r0
			sv0 := r0
			a0 := sv0
			addr.near @a1, _cli_alloc
			addr.near @a2, _cli_free
			a3 = 0
			invoke ht.doc_init
			if r0 ~= 0 then
				goto .ct_done
			end
			t0 = 1
			mem64[stack + frame.docok] = t0
			addr_stack @a1, frame.incap
			a0 = mem64[stack + frame.path]
			invoke _read_input
			if r0 == 0 then
				addr.near @a0, lit_err_read
				a1 = 28
				invoke _err
				goto .ct_done
			end
			mem64[stack + frame.inptr] = r0
			mem64[stack + frame.inlen] = r1
			// decode input with WHATWG encoding sniff (BOM / UTF-16 / <meta charset>)
			addr_stack @a4, frame.di
			a3 = 0
			a2 = mem64[stack + frame.inlen]
			a1 = mem64[stack + frame.inptr]
			a0 := sv0
			invoke ht.decode_to_doc
			if r0 ~= 0 then
				goto .ct_done
			end
			t0 = 1
			mem64[stack + frame.diok] = t0
			a0 = 1024
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .ct_done
			end
			mem64[stack + frame.tokp] = r0
			sv1 := r0
			a0 := sv1
			a1 := sv0
			invoke ht.tokenizer_init
			if r0 ~= 0 then
				goto .ct_done
			end
			t0 = 1
			mem64[stack + frame.tokok] = t0
			a0 := sv1
			a1 = mem64[stack + frame.script]
			invoke ht.tokenizer_set_scripting
			addr_stack @t0, frame.di
			a1 = mem64[t0]
			a2 = mem64[t0 + 8]
			a0 := sv1
			invoke ht.tokenizer_feed
			if r0 ~= 0 then
				goto .ct_done
			end
			a0 := sv1
			invoke ht.tokenizer_end
			.ct_loop:
			a1 := sv1
			a1 += 512
			a0 := sv1
			invoke ht.tokenizer_next
			if r0 == 0 then
				goto .ct_eof
			end
			if r0 == 2 then
				goto .ct_done
			end
			t0 = mem32[sv1 + 512]
			if t0 == 0 then
				goto .ct_eof
			end
			a1 := sv1
			a1 += 512
			a0 := sv0
			invoke _print_token
			goto .ct_loop
			.ct_eof:
			t0 = 0
			mem64[stack + frame.result] = t0
			.ct_done:
			t0 = mem64[stack + frame.tokok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.tokp]
				invoke ht.tokenizer_destroy
			end
			t0 = mem64[stack + frame.tokp]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.tokp]
				a1 = 1024
				invoke vm.free
			end
			t0 = mem64[stack + frame.diok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				addr_stack @a1, frame.di
				invoke ht.free_decoded
			end
			t0 = mem64[stack + frame.inptr]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.inptr]
				a1 = mem64[stack + frame.incap]
				invoke vm.free
			end
			t0 = mem64[stack + frame.docok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				invoke ht.doc_reset
			end
			t0 = mem64[stack + frame.docp]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				a1 = 1024
				invoke vm.free
			end
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// bench command: throughput MB/s and bytes/node
// ============================================================================

align 4
_cmd_bench:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(path: u64, script: u64, docp: u64, inptr: u64, inlen: u64, incap: u64, docok: u64, result: u64, nodes: u64, live: u64, iter: u64, t_start: u64, t_end: u64, elapsed: u64, mbs100: u64, total: u64), align 16
			mem64[stack + frame.path] = a0
			mem64[stack + frame.script] = a1
			t0 = 0
			mem64[stack + frame.docp] = t0
			t0 = 0
			mem64[stack + frame.inptr] = t0
			t0 = 0
			mem64[stack + frame.incap] = t0
			t0 = 0
			mem64[stack + frame.docok] = t0
			t0 = 1
			mem64[stack + frame.result] = t0
			t0 = 1
			mem64[stack + frame.nodes] = t0
			t0 = 0
			mem64[stack + frame.live] = t0
			a0 = 1024
			invoke vm.alloc_rw
			if r0 == 0 then
				goto .cb_done
			end
			mem64[stack + frame.docp] = r0
			sv0 := r0
			addr_stack @a1, frame.incap
			a0 = mem64[stack + frame.path]
			invoke _read_input
			if r0 == 0 then
				addr.near @a0, lit_err_read
				a1 = 28
				invoke _err
				goto .cb_done
			end
			mem64[stack + frame.inptr] = r0
			mem64[stack + frame.inlen] = r1
			t0 := sv0
			t0 += 256
			a3 = 0
			mem64[t0] = a3
			a3 := t0
			a0 := sv0
			addr.near @a1, _cli_alloc
			addr.near @a2, _cli_free
			invoke ht.doc_init
			if r0 ~= 0 then
				goto .cb_done
			end
			t0 = 1
			mem64[stack + frame.docok] = t0
			invoke otime.clock_monotonic_ns
			mem64[stack + frame.t_start] = r0
			t0 = 0
			mem64[stack + frame.iter] = t0
			.cb_loop:
			t0 = mem64[stack + frame.iter]
			if t0 >=u 10 then
				goto .cb_loop_end
			end
			a4 = mem64[stack + frame.script]
			a3 = 0
			a2 = mem64[stack + frame.inlen]
			a1 = mem64[stack + frame.inptr]
			a0 = mem64[stack + frame.docp]
			invoke ht.parse_html
			if r0 == 0 then
				goto .cb_done
			end
			t0 = mem64[stack + frame.iter]
			if t0 == 0 then
				t0 = mem64[stack + frame.docp]
				t1 = mem32[t0 + 32]
				if t1 >u 1 then
					t1 -= 1
				else
					t1 = 1
				end
				mem64[stack + frame.nodes] = t1
				t0 += 256
				t0 = mem64[t0]
				mem64[stack + frame.live] = t0
			end
			a0 = mem64[stack + frame.docp]
			invoke ht.doc_reset
			t0 = mem64[stack + frame.iter]
			t0 += 1
			mem64[stack + frame.iter] = t0
			if t0 <u 10 then
				t1 = mem64[stack + frame.docp]
				t1 += 256
				a3 = 0
				mem64[t1] = a3
				a3 := t1
				a0 = mem64[stack + frame.docp]
				addr.near @a1, _cli_alloc
				addr.near @a2, _cli_free
				invoke ht.doc_init
				if r0 ~= 0 then
					goto .cb_done
				end
				goto .cb_loop
			end
			.cb_loop_end:
			invoke otime.clock_monotonic_ns
			mem64[stack + frame.t_end] = r0
			t0 = mem64[stack + frame.t_end]
			t1 = mem64[stack + frame.t_start]
			if t0 >u t1 then
				t0 -= t1
			else
				t0 = 1
			end
			if t0 == 0 then
				t0 = 1
			end
			mem64[stack + frame.elapsed] = t0
			t1 = mem64[stack + frame.inlen]
			a3 = 10
			t1 *= a3
			mem64[stack + frame.total] = t1
			// prevent u64 overflow in total * 100000 for huge inputs
			movi @a3, 1000000
			if t0 >=u a3 then
				a0 := t0
				movi @a1, 1000
				invoke _udiv
				sv1 := r0
				t1 = mem64[stack + frame.total]
				sv2 := t1
				movi @a3, 100000000000
				if sv2 >u a3 then
					a0 := sv2
					movi @a1, 1000
					invoke _udiv
					sv2 := r0
					a0 := sv1
					movi @a1, 1000
					invoke _udiv
					if r0 == 0 then
						r0 = 1
					end
					sv1 := r0
				end
				t1 := sv2
				a3 = 100
				t1 *= a3
				a0 := t1
				a1 := sv1
				invoke _udiv
			else
				movi @a3, 100000
				t1 *= a3
				a1 := t0
				a0 := t1
				invoke _udiv
			end
			mem64[stack + frame.mbs100] = r0
			addr.near @a0, lit_bench_out
			a1 = 7
			invoke _out
			a0 = mem64[stack + frame.mbs100]
			a1 = 100
			invoke _udiv
			sv1 := r0
			a0 := sv1
			invoke _print_u64
			addr.near @a0, lit_dot
			a1 = 1
			invoke _out
			t0 = mem64[stack + frame.mbs100]
			t1 := sv1
			a3 = 100
			t1 *= a3
			t0 -= t1
			sv2 := t0
			if sv2 <u 10 then
				addr.near @a0, lit_zero
				a1 = 1
				invoke _out
			end
			a0 := sv2
			invoke _print_u64
			addr.near @a0, lit_mbs
			a1 = 6
			invoke _out
			addr.near @a0, lit_bpn
			a1 = 12
			invoke _out
			a0 = mem64[stack + frame.live]
			a1 = mem64[stack + frame.nodes]
			invoke _udiv
			a0 := r0
			invoke _print_u64
			addr.near @a0, lit_bpn_tail
			a1 = 2
			invoke _out
			a0 = mem64[stack + frame.live]
			invoke _print_u64
			addr.near @a0, lit_slash
			a1 = 1
			invoke _out
			a0 = mem64[stack + frame.nodes]
			invoke _print_u64
			addr.near @a0, lit_nodes_tail
			a1 = 8
			invoke _out
			t0 = 0
			mem64[stack + frame.result] = t0
			.cb_done:
			t0 = mem64[stack + frame.inptr]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.inptr]
				a1 = mem64[stack + frame.incap]
				invoke vm.free
			end
			t0 = mem64[stack + frame.docok]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				invoke ht.doc_reset
			end
			t0 = mem64[stack + frame.docp]
			if t0 ~= 0 then
				a0 = mem64[stack + frame.docp]
				a1 = 1024
				invoke vm.free
			end
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// main argument dispatcher
// ============================================================================

align 4
main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, r1 @ abi.ret1
		let t0 @ abi.t0, t1 @ abi.t1
		let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(argc: u64, argv: u64, cmd: u64, kind: u64, script: u64, path: u64, context: u64, idx: u64, result: u64), align 16
			mem64[stack + frame.argc] = a0
			mem64[stack + frame.argv] = a1
			t0 = 1
			mem64[stack + frame.script] = t0
			t0 = 0
			mem64[stack + frame.path] = t0
			t0 = 0
			mem64[stack + frame.context] = t0
			t0 = 2
			mem64[stack + frame.result] = t0
			if a0 <u 2 then
				addr.near @a0, lit_usage
				a1 = 99
				invoke _err
				goto .mn_done
			end
			sv0 := a1
			// Recognize --help and -h anywhere in argv -> stdout, exit 0
			t0 = 1
			mem64[stack + frame.idx] = t0
			.mn_help_loop:
			t0 = mem64[stack + frame.idx]
			t1 = mem64[stack + frame.argc]
			if t0 >=u t1 then
				goto .mn_help_done
			end
			a3 := t0
			a3 <<= 3
			t1 = sv0
			t1 += a3
			sv2 = mem64[t1]
			t0 += 1
			mem64[stack + frame.idx] = t0
			a0 := sv2
			addr.near @a1, lit_help
			a2 = 6
			invoke _streq
			if r0 ~= 0 then
				addr.near @a0, lit_usage
				a1 = 99
				invoke _out
				t0 = 0
				mem64[stack + frame.result] = t0
				goto .mn_done
			end
			a0 := sv2
			addr.near @a1, lit_h
			a2 = 2
			invoke _streq
			if r0 ~= 0 then
				addr.near @a0, lit_usage
				a1 = 99
				invoke _out
				t0 = 0
				mem64[stack + frame.result] = t0
				goto .mn_done
			end
			goto .mn_help_loop
			.mn_help_done:
			sv1 = mem64[sv0 + 8]
			mem64[stack + frame.cmd] = sv1
			t0 = 99
			mem64[stack + frame.kind] = t0
			a0 := sv1
			addr.near @a1, lit_parse
			a2 = 5
			invoke _streq
			if r0 ~= 0 then
				t0 = 0
				mem64[stack + frame.kind] = t0
				goto .mn_opts
			end
			a0 := sv1
			addr.near @a1, lit_tree
			a2 = 4
			invoke _streq
			if r0 ~= 0 then
				t0 = 1
				mem64[stack + frame.kind] = t0
				goto .mn_opts
			end
			a0 := sv1
			addr.near @a1, lit_tokenize
			a2 = 8
			invoke _streq
			if r0 ~= 0 then
				t0 = 2
				mem64[stack + frame.kind] = t0
				goto .mn_opts
			end
			a0 := sv1
			addr.near @a1, lit_fragment
			a2 = 8
			invoke _streq
			if r0 ~= 0 then
				t0 = 3
				mem64[stack + frame.kind] = t0
				goto .mn_frag_opts
			end
			a0 := sv1
			addr.near @a1, lit_bench
			a2 = 5
			invoke _streq
			if r0 ~= 0 then
				t0 = 4
				mem64[stack + frame.kind] = t0
				goto .mn_opts
			end
			addr.near @a0, lit_usage
			a1 = 99
			invoke _err
			goto .mn_done
			.mn_frag_opts:
			t0 = mem64[stack + frame.argc]
			if t0 <u 3 then
				addr.near @a0, lit_usage
				a1 = 99
				invoke _err
				goto .mn_done
			end
			t0 = mem64[sv0 + 16]
			t1 = mem8[t0]
			if t1 == '-' then
				addr.near @a0, lit_usage
				a1 = 99
				invoke _err
				goto .mn_done
			end
			mem64[stack + frame.context] = t0
			t0 = 3
			mem64[stack + frame.idx] = t0
			goto .mn_opts_loop
			.mn_opts:
			t0 = 2
			mem64[stack + frame.idx] = t0
			.mn_opts_loop:
			t0 = mem64[stack + frame.idx]
			t1 = mem64[stack + frame.argc]
			if t0 >=u t1 then
				goto .mn_run
			end
			a3 := t0
			a3 <<= 3
			t1 = sv0
			t1 += a3
			t1 = mem64[t1]
			t0 += 1
			mem64[stack + frame.idx] = t0
			sv2 := t1
			a0 := sv2
			addr.near @a1, lit_noscript
			a2 = 11
			invoke _streq
			if r0 ~= 0 then
				t0 = 0
				mem64[stack + frame.script] = t0
				goto .mn_opts_loop
			end
			t0 = mem8[sv2]
			if t0 == '-' then
				t1 = mem8[sv2 + 1]
				if t1 ~= 0 then
					addr.near @a0, lit_usage
					a1 = 99
					invoke _err
					goto .mn_done
				end
			end
			t0 = mem64[stack + frame.path]
			if t0 == 0 then
				mem64[stack + frame.path] = sv2
			end
			goto .mn_opts_loop
			.mn_run:
			t0 = mem64[stack + frame.kind]
			match t0
				when 0 then
					a2 = 0
					a1 = mem64[stack + frame.script]
					a0 = mem64[stack + frame.path]
					invoke _cmd_parse
					mem64[stack + frame.result] = r0
				when 1 then
					a2 = 1
					a1 = mem64[stack + frame.script]
					a0 = mem64[stack + frame.path]
					invoke _cmd_parse
					mem64[stack + frame.result] = r0
				when 2 then
					a1 = mem64[stack + frame.script]
					a0 = mem64[stack + frame.path]
					invoke _cmd_tokenize
					mem64[stack + frame.result] = r0
				when 3 then
					a2 = mem64[stack + frame.script]
					a1 = mem64[stack + frame.path]
					a0 = mem64[stack + frame.context]
					invoke _cmd_fragment
					mem64[stack + frame.result] = r0
				when 4 then
					a1 = mem64[stack + frame.script]
					a0 = mem64[stack + frame.path]
					invoke _cmd_bench
					mem64[stack + frame.result] = r0
			end
			.mn_done:
			r0 = mem64[stack + frame.result]
		end
		ret
	end

// ============================================================================
// literals
// ============================================================================

lit_usage:      byte "usage: hypertext <parse|tree|tokenize|fragment <ctx>|bench> [--no-script] [file] (use - for stdin)\n"
lit_err_read:   byte "error: failed to read input\n"
lit_help:       byte "--help"
lit_h:          byte "-h"
lit_parse:      byte "parse"
lit_tree:       byte "tree"
lit_tokenize:   byte "tokenize"
lit_fragment:   byte "fragment"
lit_bench:      byte "bench"
lit_noscript:   byte "--no-script"
lit_svg_colon:  byte "svg:"
lit_math_colon: byte "math:"
lit_eof:        byte "eof\n"
lit_start:      byte "start "
lit_end:        byte "end "
lit_space:      byte " "
lit_eq_quote:   byte "=\""
lit_quote:      byte "\""
lit_nl:         byte "\n"
lit_comment_q:  byte "comment \""
lit_doctype_q:  byte "doctype \""
lit_text_q:     byte "text \""
lit_pi_q:       byte "pi \""
lit_quote_nl:   byte "\"\n"
lit_quote_sp_q: byte "\" \""
lit_bench_out:  byte "bench: "
lit_dot:        byte "."
lit_zero:       byte "0"
lit_mbs:        byte " MB/s\n"
lit_bpn:        byte "bytes/node: "
lit_bpn_tail:   byte " ("
lit_slash:      byte "/"
lit_nodes_tail: byte " nodes)\n"

emit ht.rodata
emit ht.text
emit fmt.text
emit io.text
emit osfs.text
emit vm.text
emit otime.text

align host.PAGE_SIZE
text_end:
mem_end:
	emit host.footer
