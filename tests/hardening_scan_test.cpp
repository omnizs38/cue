// (1.5, security) The protections around Cue's helpers, its own process, the updater and the
// installer (docs/SECURITY.md), checked in the source, since these tests do not run Windows.
// A change that drops one of them fails here, not in someone's PC.
#include "../src/core/key_pad.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static std::string read(const char* p) {
  std::ifstream f(p);
  std::stringstream b;
  b << f.rdbuf();
  return b.str();
}
static bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
static int count(const std::string& s, const char* what) {
  int n = 0;
  for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + 1)) ++n;
  return n;
}

int main() {
  int n = 0;
  const std::string job_h = read("src/win/helper_job.h"), job = read("src/win/helper_job.cpp"),
                    thumb = read("src/win/thumbhost.cpp"), sync = read("src/win/sub_sync.cpp"),
                    sound = read("src/win/sound_parts.cpp"), warm = read("src/win/app_warm.cpp"),
                    warm_host = read("src/win/shader_warm.cpp"), main = read("src/win/main.cpp"),
                    upd = read("src/win/updater.cpp"), online = read("src/win/sub_online.cpp"),
                    setup = read("installer/setup.cpp"), make = read("Makefile");
  for (const std::string* s : {&job_h, &job, &thumb, &sync, &sound, &warm, &warm_host, &main, &upd, &online, &setup, &make})
    assert(!s->empty());
  ++n;

  // every helper runs in the one job: one process, no clipboard, no system settings, quiet crash
  for (const char* w : {"JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE", "JOB_OBJECT_LIMIT_ACTIVE_PROCESS",
                        "JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION", "JOB_OBJECT_UILIMIT_READCLIPBOARD",
                        "JOB_OBJECT_UILIMIT_WRITECLIPBOARD", "JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS",
                        "JOB_OBJECT_UILIMIT_DISPLAYSETTINGS", "JOB_OBJECT_UILIMIT_EXITWINDOWS", "JOB_OBJECT_UILIMIT_DESKTOP"})
    assert(has(job_h, w));
  ++n;
  assert(has(job, "ActiveProcessLimit = 1") && has(job, "JobObjectBasicUIRestrictions")); ++n;
  // (1.5) and a memory limit: a broken file never takes the PC's memory through a helper
  assert(has(job_h, "JOB_OBJECT_LIMIT_PROCESS_MEMORY") && has(job_h, "kMemoryLimit = (SIZE_T)1536 << 20") &&
         has(job, "ProcessMemoryLimit = kMemoryLimit") && has(read("src/win/self_check.cpp"), "ProcessMemoryLimit != helper_job::kMemoryLimit"));
  ++n;
  for (const std::string* s : {&thumb, &sync, &sound, &warm})
    assert(has(*s, "helper_job::create()") && !has(*s, "CreateJobObjectW") && has(*s, "CREATE_SUSPENDED"));
  ++n;
  // (made suspended, put in the job, and only then let run: nothing runs outside it)
  for (const std::string* s : {&thumb, &sync, &sound, &warm}) {
    const size_t a = s->find("AssignProcessToJobObject"), r = s->find("ResumeThread(pi.hThread)");
    assert(a != std::string::npos && (r == std::string::npos || a < r));
  }
  ++n;

  // the helpers that open files no one chose (the thumbnails, the warm-up's own) read them alone
  assert(count(thumb, "o(\"access-references\", \"no\")") == 1 && count(warm_host, "o(\"access-references\", \"no\")") == 1); ++n;
  // (scripts and web links stay off in every helper)
  for (const std::string* s : {&thumb, &sync, &sound, &warm_host}) assert(has(*s, "\"load-scripts\", \"no\"") && has(*s, "\"ytdl\", \"no\""));
  ++n;

  // Cue's own process: DLLs from its own safe list, Windows' own first, none at low integrity
  {
    const size_t dirs = main.find("SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)"),
                 policy = main.find("\"SetProcessMitigationPolicy\""), args = main.find("CommandLineToArgvW");
    assert(dirs != std::string::npos && policy != std::string::npos && args != std::string::npos && dirs < policy && policy < args);
    assert(has(main, "0x2 /*NoLowMandatoryLabelImages*/ | 0x4 /*PreferSystem32Images*/") && has(main, "10 /*ProcessImageLoadPolicy*/"));
  }
  ++n;

  // Cue.exe imports only KnownDLLs: the other Windows DLLs are delay-loaded (after main() has made
  // the process prefer System32), the link checks it, and nothing is loaded by a bare name
  {
    const size_t at = make.find("\nLIBS = ");
    assert(at != std::string::npos);
    const std::string libs = make.substr(at + 1, make.find('\n', at + 1) - at - 1);
    for (const char* l : {"-ldwmapi", "-lshcore", "-lwinmm", "-lwinhttp", "-lbcrypt", "-liphlpapi", "-lcrypt32"}) assert(!has(libs, l));
    assert(has(libs, "$(DELAY_LIBS) -ldelayimp"));
    assert(has(make, "DELAY_DLLS = dwmapi shcore winmm winhttp bcrypt iphlpapi crypt32"));
    const size_t rule = make.find("build/Cue/Cue.exe: $(OBJ)");
    // (12/12) and its delay-import directory names exactly those (tools/delay_directory.py)
    assert(rule != std::string::npos && make.find("check_imports.py --known-only --delay=\"$(DELAY_DLLS)\" $@", rule) < make.find("\n\n", rule));
    assert(make.find("tools/delay_directory.py $@ $(DELAY_DLLS)", rule) < make.find("\n\n", rule));
    for (const char* f : {"src/win/app.cpp", "src/win/video_enhance.cpp", "src/win/main.cpp", "src/win/mpv.cpp", "src/win/licenses.cpp",
                          "src/win/media_controls.cpp"}) {
      const std::string src = read(f);
      assert(!src.empty() && !has(src, "LoadLibraryW(") && !has(src, "LoadLibraryA("));
    }
  }
  ++n;

  // the updater installs only what the author signed: an unsigned release is not offered, and the
  // signature is checked before the downloaded installer gets its name (nothing runs before it)
  {
    assert(has(upd, "the latest release is not signed: its page, not installed") && !has(upd, "m->found = false; m->error = \"the latest release is not signed"));
    const std::string app = read("src/win/app.cpp");
    assert(has(app, "if (!upd_rel_.asset_url.empty() && (upd_rel_.sig_url.empty() || upd_rel_.sha256.empty())) { update_page(); return; }"));
    // (a download refused for its signature opens the page: the updater says so itself; this asked
    // the error to begin with "signature", and it begins with "download: ", 1.5's QA)
    assert(has(app, "m->not_signed) { upd_ = Upd::Available; update_page(); break; }") && !has(app, "rfind(\"signature\""));
    assert(has(upd, "m->not_signed = not_signed;") && has(upd, "sig_got || rel.sig_url.empty());"));
    const size_t sha = upd.find("if (digest != rel.sha256)"), check = upd.find("update_signature_ok(message, sig)"),
                 rename = upd.find("MoveFileW(part.c_str(), final_path.c_str())");
    assert(sha != std::string::npos && check != std::string::npos && rename != std::string::npos && sha < check && check < rename);
    assert(has(upd, "update_message(rel.version, rel.asset_name, digest, got)"));
  }
  ++n;

  // the updater and subtitles online: TLS 1.2 or newer, the certificate never ignored
  for (const std::string* s : {&upd, &online}) {
    assert(has(*s, "WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3"));
    assert(has(*s, "WINHTTP_OPTION_SECURE_PROTOCOLS") && has(*s, "WINHTTP_FLAG_SECURE"));
    for (const char* w : {"SECURITY_FLAG_IGNORE", "WINHTTP_OPTION_SECURITY_FLAGS", "TLS1_1", "SSL3", "SSL2", "TLS1 "})
      assert(!has(*s, w));
  }
  ++n;

  // the installer: no DLL that Windows does not keep safe is imported (they are loaded from
  // System32 by name), its folder gets its own permissions, and the cleanup's cmd.exe is the
  // system's one, run from the system folder
  {
    const size_t at = make.find("SETUP_LIBS = ");
    assert(at != std::string::npos);
    const std::string libs = make.substr(at, make.find('\n', at) - at);
    assert(has(make, "check_imports.py --known-only $@") && !has(libs, "-ldwmapi") && !has(libs, "-lshcore"));
  }
  ++n;
  assert(count(setup, "LOAD_LIBRARY_SEARCH_SYSTEM32") >= 2 && has(setup, "L\"dwmapi.dll\"") && has(setup, "L\"shcore.dll\"")); ++n;
  assert(!has(setup, "#include <dwmapi.h>\n") || has(setup, "DwmSetWindowAttribute")); ++n;
  assert(has(setup, "protect_cue_folder(job.dir, made_now);") && has(setup, "const bool made_now = r == ERROR_SUCCESS;") && has(setup, "PROTECTED_DACL_SECURITY_INFORMATION")); ++n;
  assert(has(setup, "GetSystemDirectoryW") && has(setup, "\\\\cmd.exe")); ++n;

  // (2/12, the review) a release Cue cannot check goes to its page, never installed; another account's
  // C:\Cue sends this one to its own folder; an older folder of another account is not taken over;
  // and the self-check that runs the rest on a real Windows is there
  {
    const std::string check = read("src/win/self_check.cpp");
    assert(has(setup, "!writable_folder(default_dir)") && has(setup, "FOLDERID_UserProgramFiles"));
    assert(has(setup, "mine = owner && EqualSid(owner, me);") && has(setup, "if (!mine) return false;"));
    assert(has(main, "\"--self-check\"") && has(main, "\"--helper-probe\"") && has(check, "helper_job::create()") &&
           has(check, "ecdsa_p256_verify(kUpdateKeys[which]"));
  }
  ++n;

  // the service's key is never plain text in Cue.exe: padded by the Makefile, undone by key_pad.h
  {
    assert(has(make, "-DCUE_OSDB_KEY_HEX=") && !has(make, "-DCUE_OSDB_KEY='") && has(online, "unpad_key(CUE_OSDB_KEY_HEX)"));
    // (the Makefile's pad and key_pad.h's, the same: a made-up key there and back)
    assert(unpad_key("2d3f5b00b2b5d116134d6ed7a2e0497f5242bdd3f303236e4cbcc2f24731497f") == "NotARealKey000aaaBBBcccDDDeee111");
    assert(unpad_key("zz").empty() && unpad_key("").empty());
  }
  ++n;

  std::printf("Hardening: helpers in a job of one process with no clipboard, thumbnails read alone, system DLLs first, TLS 1.2+, the installer's DLLs and folder (%d checks) passed\n", n);
}
