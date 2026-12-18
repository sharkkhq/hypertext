// tests/espresso_c_abi.asm — Freestanding C ABI Object Driver for Espresso JS
// Bundles Espresso into a relocatable ELF64 object for live dual-arch
// Espresso JS + Hypertext DOM integration testing (x86_64 SysV + AArch64 AAPCS64).

module_version 1, 0, 0

import "espresso/lib.asm" as js
import "espresso/core.asm" as core

assert core.VmState.host_ctx == 64

alias espresso_init                 = js.espresso_init
alias espresso_eval                 = js.espresso_eval
alias espresso_run_jobs             = js.espresso_run_jobs
alias espresso_destroy              = js.espresso_destroy
alias espresso_set_host_ctx         = js.espresso_set_host_ctx
alias espresso_set_host_native_hook = js.espresso_set_host_native_hook
alias espresso_register_native      = js.espresso_register_native
alias espresso_format_value         = js.espresso_format_value
alias espresso_format_exception     = js.espresso_format_exception

export espresso_init, function
export espresso_eval, function
export espresso_run_jobs, function
export espresso_destroy, function
export espresso_set_host_ctx, function
export espresso_set_host_native_hook, function
export espresso_register_native, function
export espresso_format_value, function
export espresso_format_exception, function
export espresso_get_host_ctx, function
export espresso_make_string, function

contract espresso_get_host_ctx
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract espresso_make_string
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

region rodata, alloc, align=16
	emit js.rodata
end

region text, alloc, exec, align=16
	emit js.text

align 4
espresso_get_host_ctx:
	do
		let a0 @ abi.arg0, r0 @ abi.ret0
		r0 = mem64[a0 + core.VmState.host_ctx]
		ret
	end

align 4
espresso_make_string:
	do
		let r0 @ abi.ret0, t0 @ abi.t0
		frame save abi.lr, align 16
			invoke core.str_new_utf8
			if r0 == 0 then
				movi @r0, core.VAL_NULL
			else
				movi @t0, core.TAG_STRING
				r0 |= t0
			end
		end
		ret
	end
end
