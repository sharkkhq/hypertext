// hypertext/scan.asm — Guard-Page-Safe SIMD & Scalar HTML Structural Scanners
// 0 bytes emitted on import (`region text`), pin-safe, strictly [ptr, ptr+len) bounds.
// Hot paths use SSE2 (x86_64) and ASIMD/NEON (aarch64) 16 bytes/iter with exact scalar tails.

module_version 1, 0, 0

if_arch x86_64
	// hydro: function data(ptr: *const u8, len: usize): usize
	contract data
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_dq(ptr: *const u8, len: usize): usize
	contract attr_dq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_sq(ptr: *const u8, len: usize): usize
	contract attr_sq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function rawtext(ptr: *const u8, len: usize): usize
	contract rawtext
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm6, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function escape_text(ptr: *const u8, len: usize): usize
	contract escape_text
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function escape_attr(ptr: *const u8, len: usize): usize
	contract escape_attr
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_uq(ptr: *const u8, len: usize): usize
	contract attr_uq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function tag_lower(ptr: *const u8, len: usize): usize
	contract tag_lower
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function ascii_no_cr(ptr: *const u8, len: usize): usize
	contract ascii_no_cr
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm1, flags
		stack_max 0
		stack_net 0
	end

	contract _scan_4bytes_x64
		inputs    abi.arg0, abi.arg1, r8, r9
		outputs   abi.ret0
		clobbers  abi.volatile_gp, xmm0..xmm7, flags
		stack_max 0
		stack_net 0
	end
elseif_arch aarch64
	// hydro: function data(ptr: *const u8, len: usize): usize
	contract data
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_dq(ptr: *const u8, len: usize): usize
	contract attr_dq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_sq(ptr: *const u8, len: usize): usize
	contract attr_sq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function rawtext(ptr: *const u8, len: usize): usize
	contract rawtext
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function escape_text(ptr: *const u8, len: usize): usize
	contract escape_text
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function escape_attr(ptr: *const u8, len: usize): usize
	contract escape_attr
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function attr_uq(ptr: *const u8, len: usize): usize
	contract attr_uq
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function tag_lower(ptr: *const u8, len: usize): usize
	contract tag_lower
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v7, flags
		stack_max 0
		stack_net 0
	end

	// hydro: function ascii_no_cr(ptr: *const u8, len: usize): usize
	contract ascii_no_cr
		inputs    abi.arg0, abi.arg1
		outputs   abi.ret0
		clobbers  abi.volatile_gp, v0..v3, flags
		stack_max 0
		stack_net 0
	end

	contract _scan_4bytes_a64
		inputs    x0, x1, x2, x3
		outputs   x0
		clobbers  x1..x9, v0..v7, flags
		stack_max 0
		stack_net 0
	end
end

// hydro: function is_all_ascii_ws(ptr: *const u8, len: usize): bool
contract is_all_ascii_ws
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_max 0
	stack_net 0
end

region text, align=16

if_arch x86_64
	// Shared 4-byte delimiter SIMD scanner on x86_64 (SSE2):
	// Scans [arg0, arg0+arg1) for any of: r8b, r9b, 0x0D ('\r'), 0x00 ('\0').
	// Returns offset of first match, or arg1 if none.
	align 16
	data:
		mov r8d, 0x3C
		mov r9d, 0x26
		jmp _scan_4bytes_x64

		align 16
	attr_dq:
		mov r8d, 0x22
		mov r9d, 0x26
		jmp _scan_4bytes_x64

		align 16
	attr_sq:
		mov r8d, 0x27
		mov r9d, 0x26
		jmp _scan_4bytes_x64

		align 16
	_scan_4bytes_x64:
		// Portable over sysv_x64 (rdi, rsi) & win64_x64 (rcx, rdx): normalize into r10=ptr, r11=len
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		movd xmm0, r8d
		punpcklbw xmm0, xmm0
		punpcklwd xmm0, xmm0
		pshufd xmm0, xmm0, 0
		movd xmm1, r9d
		punpcklbw xmm1, xmm1
		punpcklwd xmm1, xmm1
		pshufd xmm1, xmm1, 0
		mov eax, 0x0D0D0D0D
		movd xmm2, eax
		pshufd xmm2, xmm2, 0
		pxor xmm3, xmm3
		xor ecx, ecx
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm4, oword [r10 + rcx]
		movdqa xmm5, xmm4
		movdqa xmm6, xmm4
		movdqa xmm7, xmm4
		pcmpeqb xmm4, xmm0
		pcmpeqb xmm5, xmm1
		pcmpeqb xmm6, xmm2
		pcmpeqb xmm7, xmm3
		por xmm4, xmm5
		por xmm6, xmm7
		por xmm4, xmm6
		pmovmskb eax, xmm4
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, r8d
		je .done
		cmp eax, r9d
		je .done
		cmp eax, 0x0D
		je .done
		test eax, eax
		jz .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	rawtext:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		mov eax, 0x3C3C3C3C
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
		mov eax, 0x0D0D0D0D
		movd xmm1, eax
		pshufd xmm1, xmm1, 0
		pxor xmm2, xmm2
		xor ecx, ecx
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm3, oword [r10 + rcx]
		movdqa xmm4, xmm3
		movdqa xmm5, xmm3
		pcmpeqb xmm3, xmm0
		pcmpeqb xmm4, xmm1
		pcmpeqb xmm5, xmm2
		por xmm3, xmm4
		por xmm3, xmm5
		pmovmskb eax, xmm3
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x3C
		je .done
		cmp eax, 0x0D
		je .done
		test eax, eax
		jz .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	escape_text:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		xor ecx, ecx
		cmp r11, 16
		jb .tail
		mov eax, 0x26262626
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
		mov eax, 0x3C3C3C3C
		movd xmm1, eax
		pshufd xmm1, xmm1, 0
		mov eax, 0x3E3E3E3E
		movd xmm2, eax
		pshufd xmm2, xmm2, 0
		mov eax, 0xC2C2C2C2
		movd xmm3, eax
		pshufd xmm3, xmm3, 0
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm4, oword [r10 + rcx]
		movdqa xmm5, xmm4
		movdqa xmm6, xmm4
		movdqa xmm7, xmm4
		pcmpeqb xmm4, xmm0
		pcmpeqb xmm5, xmm1
		pcmpeqb xmm6, xmm2
		pcmpeqb xmm7, xmm3
		por xmm4, xmm5
		por xmm6, xmm7
		por xmm4, xmm6
		pmovmskb eax, xmm4
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x26
		je .done
		cmp eax, 0x3C
		je .done
		cmp eax, 0x3E
		je .done
		cmp eax, 0xC2
		je .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	escape_attr:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		xor ecx, ecx
		cmp r11, 16
		jb .tail
		mov eax, 0x26262626
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
		mov eax, 0x3C3C3C3C
		movd xmm1, eax
		pshufd xmm1, xmm1, 0
		mov eax, 0x3E3E3E3E
		movd xmm2, eax
		pshufd xmm2, xmm2, 0
		mov eax, 0x22222222
		movd xmm3, eax
		pshufd xmm3, xmm3, 0
		mov eax, 0xC2C2C2C2
		movd xmm4, eax
		pshufd xmm4, xmm4, 0
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm5, oword [r10 + rcx]
		movdqa xmm7, xmm5
		pcmpeqb xmm7, xmm0
		movdqa xmm6, xmm5
		pcmpeqb xmm6, xmm1
		por xmm7, xmm6
		movdqa xmm6, xmm5
		pcmpeqb xmm6, xmm2
		por xmm7, xmm6
		movdqa xmm6, xmm5
		pcmpeqb xmm6, xmm3
		por xmm7, xmm6
		pcmpeqb xmm5, xmm4
		por xmm7, xmm5
		pmovmskb eax, xmm7
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x26
		je .done
		cmp eax, 0x3C
		je .done
		cmp eax, 0x3E
		je .done
		cmp eax, 0x22
		je .done
		cmp eax, 0xC2
		je .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	attr_uq:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		xor ecx, ecx
		cmp r11, 16
		jb .tail
		mov eax, 0x20202020
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
		mov eax, 0x3E3E3E3E
		movd xmm1, eax
		pshufd xmm1, xmm1, 0
		mov eax, 0x26262626
		movd xmm2, eax
		pshufd xmm2, xmm2, 0
		mov eax, 0x0D0D0D0D
		movd xmm3, eax
		pshufd xmm3, xmm3, 0
		pxor xmm4, xmm4
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm5, oword [r10 + rcx]
		movdqa xmm7, xmm5
		pcmpeqb xmm7, xmm0
		movdqa xmm6, xmm5
		pcmpeqb xmm6, xmm1
		por xmm7, xmm6
		movdqa xmm6, xmm5
		pcmpeqb xmm6, xmm2
		por xmm7, xmm6
		psubusb xmm5, xmm3
		pcmpeqb xmm5, xmm4
		por xmm7, xmm5
		pmovmskb eax, xmm7
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rcx, rax
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x20
		je .done
		cmp eax, 0x3E
		je .done
		cmp eax, 0x26
		je .done
		test eax, eax
		jz .done
		cmp eax, 0x09
		je .done
		cmp eax, 0x0A
		je .done
		cmp eax, 0x0C
		je .done
		cmp eax, 0x0D
		je .done
		add rcx, 1
		jmp .q16
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x20
		je .done
		cmp eax, 0x3E
		je .done
		cmp eax, 0x26
		je .done
		test eax, eax
		jz .done
		cmp eax, 0x09
		je .done
		cmp eax, 0x0A
		je .done
		cmp eax, 0x0C
		je .done
		cmp eax, 0x0D
		je .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	tag_lower:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		xor ecx, ecx
		cmp r11, 16
		jb .tail
		mov eax, 0x61616161
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
		mov eax, 0x19191919
		movd xmm1, eax
		pshufd xmm1, xmm1, 0
		mov eax, 0x30303030
		movd xmm2, eax
		pshufd xmm2, xmm2, 0
		mov eax, 0x09090909
		movd xmm3, eax
		pshufd xmm3, xmm3, 0
		pxor xmm4, xmm4
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm5, oword [r10 + rcx]
		movdqa xmm6, xmm5
		psubb xmm6, xmm0
		psubusb xmm6, xmm1
		pcmpeqb xmm6, xmm4
		psubb xmm5, xmm2
		psubusb xmm5, xmm3
		pcmpeqb xmm5, xmm4
		por xmm6, xmm5
		pmovmskb eax, xmm6
		xor eax, 0xFFFF
		test eax, eax
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		lea edx, [rax - 0x61]
		cmp edx, 25
		jbe .next
		lea edx, [rax - 0x30]
		cmp edx, 9
		ja .done
	.next:
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret

		align 16
	ascii_no_cr:
		if_abi win64_x64
			mov r10, rcx
			mov r11, rdx
		else
			mov r10, rdi
			mov r11, rsi
		end
		xor ecx, ecx
		cmp r11, 16
		jb .tail
		mov eax, 0x0D0D0D0D
		movd xmm0, eax
		pshufd xmm0, xmm0, 0
	.q16:
		mov rax, r11
		sub rax, rcx
		cmp rax, 16
		jb .tail
		movdqu xmm1, oword [r10 + rcx]
		pmovmskb eax, xmm1
		pcmpeqb xmm1, xmm0
		pmovmskb edx, xmm1
		or eax, edx
		jnz .found_vec
		add rcx, 16
		jmp .q16
	.found_vec:
		bsf eax, eax
		add rax, rcx
		ret
	.tail:
		cmp rcx, r11
		jae .done
		movzx eax, byte [r10 + rcx]
		cmp eax, 0x80
		jae .done
		cmp eax, 0x0D
		je .done
		add rcx, 1
		jmp .tail
	.done:
		mov rax, rcx
		ret
	elseif_arch aarch64
		align 4
	data:
		mov w2, 0x3C
		mov w3, 0x26
		b _scan_4bytes_a64

		align 4
	attr_dq:
		mov w2, 0x22
		mov w3, 0x26
		b _scan_4bytes_a64

		align 4
	attr_sq:
		mov w2, 0x27
		mov w3, 0x26
		b _scan_4bytes_a64

		align 4
	_scan_4bytes_a64:
		dup v0.16b, w2
		dup v1.16b, w3
		mov w4, 0x0D
		dup v2.16b, w4
		movi v3.16b, 0
		mov x4, x0
		mov x5, x1
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q4, [x4]
		cmeq v5.16b, v4.16b, v0.16b
		cmeq v6.16b, v4.16b, v1.16b
		cmeq v7.16b, v4.16b, v2.16b
		cmeq v4.16b, v4.16b, v3.16b
		orr v5.16b, v5.16b, v6.16b
		orr v7.16b, v7.16b, v4.16b
		orr v5.16b, v5.16b, v7.16b
		umov x6, v5.d[0]
		umov x7, v5.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, w2
		b.eq .done
		cmp w6, w3
		b.eq .done
		cmp w6, 0x0D
		b.eq .done
		cbz w6, .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	rawtext:
		mov w2, 0x3C
		dup v0.16b, w2
		mov w3, 0x0D
		dup v1.16b, w3
		movi v2.16b, 0
		mov x4, x0
		mov x5, x1
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q3, [x4]
		cmeq v4.16b, v3.16b, v0.16b
		cmeq v5.16b, v3.16b, v1.16b
		cmeq v6.16b, v3.16b, v2.16b
		orr v4.16b, v4.16b, v5.16b
		orr v4.16b, v4.16b, v6.16b
		umov x6, v4.d[0]
		umov x7, v4.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, 0x3C
		b.eq .done
		cmp w6, 0x0D
		b.eq .done
		cbz w6, .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	escape_text:
		mov x4, x0
		mov x5, x1
		cmp x5, 16
		b.lo .tail
		mov w2, 0x26
		dup v0.16b, w2
		mov w2, 0x3C
		dup v1.16b, w2
		mov w2, 0x3E
		dup v2.16b, w2
		mov w2, 0xC2
		dup v3.16b, w2
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q4, [x4]
		cmeq v5.16b, v4.16b, v0.16b
		cmeq v6.16b, v4.16b, v1.16b
		cmeq v7.16b, v4.16b, v2.16b
		cmeq v4.16b, v4.16b, v3.16b
		orr v5.16b, v5.16b, v6.16b
		orr v7.16b, v7.16b, v4.16b
		orr v5.16b, v5.16b, v7.16b
		umov x6, v5.d[0]
		umov x7, v5.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, 0x26
		b.eq .done
		cmp w6, 0x3C
		b.eq .done
		cmp w6, 0x3E
		b.eq .done
		cmp w6, 0xC2
		b.eq .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	escape_attr:
		mov x4, x0
		mov x5, x1
		cmp x5, 16
		b.lo .tail
		mov w2, 0x26
		dup v0.16b, w2
		mov w2, 0x3C
		dup v1.16b, w2
		mov w2, 0x3E
		dup v2.16b, w2
		mov w2, 0x22
		dup v3.16b, w2
		mov w2, 0xC2
		dup v4.16b, w2
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q5, [x4]
		cmeq v7.16b, v5.16b, v0.16b
		cmeq v6.16b, v5.16b, v1.16b
		orr v7.16b, v7.16b, v6.16b
		cmeq v6.16b, v5.16b, v2.16b
		orr v7.16b, v7.16b, v6.16b
		cmeq v6.16b, v5.16b, v3.16b
		orr v7.16b, v7.16b, v6.16b
		cmeq v6.16b, v5.16b, v4.16b
		orr v7.16b, v7.16b, v6.16b
		umov x6, v7.d[0]
		umov x7, v7.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, 0x26
		b.eq .done
		cmp w6, 0x3C
		b.eq .done
		cmp w6, 0x3E
		b.eq .done
		cmp w6, 0x22
		b.eq .done
		cmp w6, 0xC2
		b.eq .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	attr_uq:
		mov x4, x0
		mov x5, x1
		cmp x5, 16
		b.lo .tail
		mov w2, 0x20
		dup v0.16b, w2
		mov w2, 0x3E
		dup v1.16b, w2
		mov w2, 0x26
		dup v2.16b, w2
		mov w2, 0x0D
		dup v3.16b, w2
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q5, [x4]
		cmeq v7.16b, v5.16b, v0.16b
		cmeq v6.16b, v5.16b, v1.16b
		orr v7.16b, v7.16b, v6.16b
		cmeq v6.16b, v5.16b, v2.16b
		orr v7.16b, v7.16b, v6.16b
		cmhs v6.16b, v3.16b, v5.16b
		orr v7.16b, v7.16b, v6.16b
		umov x6, v7.d[0]
		umov x7, v7.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		mov x9, 0
		cbnz x6, .found_lane
		mov x9, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x9, x9, x6
		add x4, x4, x9
		sub x5, x5, x9
		ldrb w6, [x4]
		cmp w6, 0x20
		b.eq .done
		cmp w6, 0x3E
		b.eq .done
		cmp w6, 0x26
		b.eq .done
		cbz w6, .done
		cmp w6, 0x09
		b.eq .done
		cmp w6, 0x0A
		b.eq .done
		cmp w6, 0x0C
		b.eq .done
		cmp w6, 0x0D
		b.eq .done
		add x4, x4, 1
		sub x5, x5, 1
		b .q16
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, 0x20
		b.eq .done
		cmp w6, 0x3E
		b.eq .done
		cmp w6, 0x26
		b.eq .done
		cbz w6, .done
		cmp w6, 0x09
		b.eq .done
		cmp w6, 0x0A
		b.eq .done
		cmp w6, 0x0C
		b.eq .done
		cmp w6, 0x0D
		b.eq .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	tag_lower:
		mov x4, x0
		mov x5, x1
		cmp x5, 16
		b.lo .tail
		mov w2, 0x61
		dup v0.16b, w2
		mov w2, 25
		dup v1.16b, w2
		mov w2, 0x30
		dup v2.16b, w2
		mov w2, 9
		dup v3.16b, w2
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q5, [x4]
		sub v6.16b, v5.16b, v0.16b
		cmhs v6.16b, v1.16b, v6.16b
		sub v7.16b, v5.16b, v2.16b
		cmhs v7.16b, v3.16b, v7.16b
		orr v6.16b, v6.16b, v7.16b
		mvn v6.16b, v6.16b
		umov x6, v6.d[0]
		umov x7, v6.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		sub w7, w6, 0x61
		cmp w7, 25
		b.ls .next
		sub w7, w6, 0x30
		cmp w7, 9
		b.hi .done
	.next:
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret

		align 4
	ascii_no_cr:
		mov x4, x0
		mov x5, x1
		cmp x5, 16
		b.lo .tail
		mov w2, 0x0D
		dup v0.16b, w2
	.q16:
		cmp x5, 16
		b.lo .tail
		ldr q1, [x4]
		cmeq v2.16b, v1.16b, v0.16b
		cmlt v3.16b, v1.16b, 0
		orr v2.16b, v2.16b, v3.16b
		umov x6, v2.d[0]
		umov x7, v2.d[1]
		orr x8, x6, x7
		cbnz x8, .found_vec
		add x4, x4, 16
		sub x5, x5, 16
		b .q16
	.found_vec:
		sub x4, x4, x0
		cbnz x6, .found_lane
		add x4, x4, 8
		mov x6, x7
	.found_lane:
		rbit x6, x6
		clz x6, x6
		lsr x6, x6, 3
		add x0, x4, x6
		ret
	.tail:
		cbz x5, .done
		ldrb w6, [x4]
		cmp w6, 0x80
		b.hs .done
		cmp w6, 0x0D
		b.eq .done
		add x4, x4, 1
		sub x5, x5, 1
		b .tail
	.done:
		sub x0, x4, x0
		ret
end

align 4
is_all_ascii_ws:
	do
		let p @ abi.arg0, n @ abi.arg1, idx @ abi.t0, v @ abi.t1, r0 @ abi.ret0
		idx = 0
		while idx <u n do
			v = mem8[p]
			if v == 0x20 then
				p += 1
				idx += 1
				continue
			end
			if v == 0x0A then
				p += 1
				idx += 1
				continue
			end
			if v == 0x09 then
				p += 1
				idx += 1
				continue
			end
			if v == 0x0D then
				p += 1
				idx += 1
				continue
			end
			if v == 0x0C then
				p += 1
				idx += 1
				continue
			end
			r0 = 0
			ret
		end
		r0 = 1
		ret
	end

end
