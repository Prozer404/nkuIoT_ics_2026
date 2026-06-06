#include "cpu/exec.h"

make_EHelper(jmp) {
  decoding.is_jmp = 1;
  print_asm("jmp %x", decoding.jmp_eip);
}

make_EHelper(jcc) {
  uint8_t subcode = decoding.opcode & 0xf;
  rtl_setcc(&t2, subcode);
  decoding.is_jmp = t2;
  print_asm("j%s %x", get_cc_name(subcode), decoding.jmp_eip);
}

make_EHelper(jmp_rm) {
  if (id_dest->type == OP_TYPE_MEM) {
    rtl_lm(&decoding.jmp_eip, &id_dest->addr, 4);
  }
  else {
    decoding.jmp_eip = id_dest->val;
  }
  decoding.is_jmp = 1;
  print_asm("jmp *%s", id_dest->str);
}

make_EHelper(call) {
  rtl_li(&t0, decoding.seq_eip);
  rtl_push(&t0);
  decoding.is_jmp = 1;
  print_asm("call %x", decoding.jmp_eip);
}

make_EHelper(ret) {
  rtl_pop(&t0);
  decoding.jmp_eip = t0;
  decoding.is_jmp = 1;
  print_asm("ret");
}

make_EHelper(call_rm) {
  rtl_li(&t0, decoding.seq_eip);
  rtl_push(&t0);
  decoding.jmp_eip = id_dest->val;
  decoding.is_jmp = 1;
  print_asm("call *%s", id_dest->str);
}
