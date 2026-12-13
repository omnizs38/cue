// (1.5, security) Cue's self-check: "Cue.exe --self-check" (TESTAR\conferir-seguranca.bat), for the
// parts of 1.5's security that only a real Windows can run: the update signature through Windows'
// own cryptography (a test signature, and one by each of the author's keys), the helpers' job (a
// real helper started in it plays a second of sound, inside its limits), the Windows DLLs taken
// from System32, and the process's DLL rule. It says each in a message box, and returns 0 when all
// passed. "--helper-probe" is the helper it starts.
#pragma once

int self_check_main();
int helper_probe_main(bool outside);
