// EKA2 entry contract: R4 is reason; SP points at thread-create information.
// The C++ adapter initializes SDK heap/DLLs and exits through User::Exit.
.syntax unified
.arch armv5t
.arm
.section .text.startup, "ax", %progbits
.global _E32Startup
.type _E32Startup, %function
_E32Startup:
  .word 0xe31f0000
  cmp r4, #1
  b .Lstart
  .word 0
.Lstart:
  cmp r4, #4
  beq .Lexception
  mov r0, r4
  mov r1, sp
  bic sp, sp, #7
  bl SymbianRunThread
.Lhalt:
  b .Lhalt
// The kernel comes back here for a thread with an exception handler, as in the
// original uc_exe.cia. SP points at type, code, fault address, fault status,
// CPSR and r0-r15. The handler may change them; it may also leave the thread.
.Lexception:
  mov r0, sp
  ldr r4, [sp, #16]
  tst r4, #0x20
  ldrne r1, [sp, #80]
  orrne r1, r1, #1
  strne r1, [sp, #80]
  mov r11, sp
  bic sp, sp, #4
  bl SymbianHandleException
  add sp, r11, #16
  ldr r4, [sp], #4
  bic r4, r4, #0x20
  msr cpsr_fs, r4
  ldmia sp, {r0-r15}
.size _E32Startup, . - _E32Startup
.section .note.GNU-stack, "", %progbits
