/* stm32f756zg: 1 MB de flash e 320 KB de ram continua
 * dtcm 64 KB (0x20000000) + sram1 240 KB (0x20010000) + sram2 16 KB (0x2004C000).
 * o d-cache fica desligado, entao nao ha problema de coerencia em nenhuma regiao.
 */

ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 1024K
  RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 320K
}

/* pilha principal (msp) no topo da sram2; o freertos usa o heap_4 em .bss */
_estack = ORIGIN(RAM) + LENGTH(RAM);
_Min_Stack_Size = 0x800;

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } > FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
  } > FLASH

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
  .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > FLASH

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data .data.*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH
  _sidata = LOADADDR(.data);

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss .bss.*)
    *(COMMON)
    /* a tabela dma fica a partir do inicio da sram1, apos a dtcm. */
    . = MAX(., ORIGIN(RAM) + 64K);
    . = ALIGN(4);
    *(.dma_samples)
    . = ALIGN(8);
    _ebss = .;
  } > RAM

  ASSERT(_ebss <= _estack - _Min_Stack_Size, "sem espaco para a pilha principal")
}
