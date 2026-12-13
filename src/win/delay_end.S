/* (1.5, 12/12) The end of Cue's delay-load descriptors: 32 zero bytes right after them (dlltool puts
   each one in .text$2; .text$3 comes next). tools/delay_directory.py points the PE's delay-import
   directory at them, so every PE reader, an antivirus included, sees the delay-loaded DLLs as it
   would in a program linked by Microsoft's linker (Makefile, docs/SECURITY.md). */
  .section .text$3,"dr"
  .balign 16
  .globl __cue_delay_import_end
__cue_delay_import_end:
  .space 32
