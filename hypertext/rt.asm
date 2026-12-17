// hypertext/rt.asm — Minimal Portable 6-ABI Runtime Bridge (0 bytes on import)
// Provides indirect callback trampolines (<=4 GP args, portable across all 6 ABIs)
// for caller-owned page allocators, serializer sinks, and DOM mutation hooks.

module_version 1, 0, 0

// hydro: function call1(fn_ptr: u64, a: u64): u64
// hydro: function call2(fn_ptr: u64, a: u64, b: u64): u64
// hydro: function call3(fn_ptr: u64, a: u64, b: u64, c: u64): u64
// hydro: function call4(fn_ptr: u64, a: u64, b: u64, c: u64, d: u64): u64

contract _cb1
	callback
		inputs    abi.arg0
		outputs   abi.ret0
		clobbers  abi.volatile_gp, flags
		stack_net 0
	end

	contract _cb2
		callback
			inputs    abi.arg0, abi.arg1
			outputs   abi.ret0
			clobbers  abi.volatile_gp, flags
			stack_net 0
		end

		contract _cb3
			callback
				inputs    abi.arg0, abi.arg1, abi.arg2
				outputs   abi.ret0
				clobbers  abi.volatile_gp, flags
				stack_net 0
			end

			contract _cb4
				callback
					inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
					outputs   abi.ret0
					clobbers  abi.volatile_gp, flags
					stack_net 0
				end

				contract call1
					inputs    abi.arg0, abi.arg1
					outputs   abi.ret0
					clobbers  abi.volatile_gp, flags
					stack_net 0
				end

				contract call2
					inputs    abi.arg0, abi.arg1, abi.arg2
					outputs   abi.ret0
					clobbers  abi.volatile_gp, flags
					stack_net 0
				end

				contract call3
					inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
					outputs   abi.ret0
					clobbers  abi.volatile_gp, flags
					stack_net 0
				end

				contract call4
					inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
					outputs   abi.ret0
					clobbers  abi.volatile_gp, flags
					stack_net 0
				end

				region text, align=16

				align 4
				call1:
					do
						let fn @ abi.t0, a0 @ abi.arg0, a1 @ abi.arg1, r0 @ abi.ret0
						if a0 == 0 then
							r0 = 0
							ret
						end
						frame save abi.lr, align 16
							fn := a0
							a0 := a1
							invoke_ind @fn // advise:contract _cb1
						end
						ret
					end

				align 4
				call2:
					do
						let fn @ abi.t0, a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, r0 @ abi.ret0
						if a0 == 0 then
							r0 = 0
							ret
						end
						frame save abi.lr, align 16
							fn := a0
							a0 := a1
							a1 := a2
							invoke_ind @fn // advise:contract _cb2
						end
						ret
					end

				align 4
				call3:
					do
						let fn @ abi.t0, a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, r0 @ abi.ret0
						if a0 == 0 then
							r0 = 0
							ret
						end
						frame save abi.lr, align 16
							fn := a0
							a0 := a1
							a1 := a2
							a2 := a3
							invoke_ind @fn // advise:contract _cb3
						end
						ret
					end

				align 4
				call4:
					do
						let fn @ abi.t0, a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, r0 @ abi.ret0
						if a0 == 0 then
							r0 = 0
							ret
						end
						frame save abi.lr, align 16
							fn := a0
							a0 := a1
							a1 := a2
							a2 := a3
							a3 := a4
							invoke_ind @fn // advise:contract _cb4
						end
						ret
					end

				end
