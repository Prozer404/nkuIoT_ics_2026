#include "cpu/exec.h"

void diff_test_skip_qemu();
void diff_test_skip_nemu();

make_EHelper(lidt) {
  print_asm_template1(lidt);
}

make_EHelper(mov_r2cr) {
  print_asm("movl %%%s,%%cr%d", reg_name(id_src->reg, 4), id_dest->reg);
}

make_EHelper(mov_cr2r) {
  print_asm("movl %%cr%d,%%%s", id_src->reg, reg_name(id_dest->reg, 4));

#ifdef DIFF_TEST
  diff_test_skip_qemu();
#endif
}

make_EHelper(int) {
  print_asm("int %s", id_dest->str);

#ifdef DIFF_TEST
  diff_test_skip_nemu();
#endif
}

make_EHelper(iret) {
  print_asm("iret");
}

uint32_t pio_read(ioaddr_t, int);
void pio_write(ioaddr_t, int, uint32_t);

make_EHelper(in) {
  if (id_dest->width == 1) {
    rtl_li(&t0, pio_read(id_src->val, 1));
    rtl_sr_b(R_AL, &t0);
  }
  else {
    rtl_li(&t0, pio_read(id_src->val, 2));
    rtl_sr_w(R_AX, &t0);
  }
  print_asm_template2(in);

#ifdef DIFF_TEST
  diff_test_skip_qemu();
#endif
}

make_EHelper(out) {
  if (id_src->width == 1) {
    rtl_lr_b(&t0, R_AL);
    pio_write(id_dest->val, 1, t0);
  }
  else {
    rtl_lr_w(&t0, R_AX);
    pio_write(id_dest->val, 2, t0);
  }
  print_asm_template2(out);

#ifdef DIFF_TEST
  diff_test_skip_qemu();
#endif
}
