// utilities/oms/oms_ext_file_support.ex.c -- the reference's external-file writer, component 7 of
// the 56-source closure in sim/tools/opnet/README.md. It depends on nothing else in that closure.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was read off
// the reference's own control flow in ref/src/oms_ext_file_support.ex.c and is cited by line.
//
// The handle is driven directly rather than through Oms_Ext_File_Handle_Get, and that is a choice
// with a reason: OmsT_Ext_File_Desc is a PUBLIC struct in oms_ext_file_support.h (:23-27), two
// fields wide, while Handle_Get reaches for op_sim_info_get (OPC_SIM_INFO_OUTPUT_FILE_NAME) and a
// model directory that this product has neither of. So Handle_Get and Oms_Ext_File_Clear, which
// needs the same, are NOT driven here -- named rather than quietly left out -- and everything that
// writes through a handle is driven in full, on a real file in a temporary directory.
//
// One thing that has to be understood before any of it makes sense, and it cost this test a draft:
// FILE_HANDLE_CHECK (:58) guards EVERY entry point including Oms_Ext_File_Open itself, and it
// tests `hndl->file_ptr == OPC_NIL`. So Open cannot open a handle that has never been opened --
// the stale pointer an earlier fclose left behind IS the flag that says "this handle is real", and
// only Handle_Get ever sets it the first time, by fopen-ing the file itself. The fixture below
// therefore does that same first fopen, which is what Handle_Get does and not something invented
// here.

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <string>

extern "C" {
#include "opnet.h"
#include "oms_ext_file_support.h"
#include "prg_file_funcs.h"
}

namespace {

// A directory of its own per case, removed on the way out however the case leaves.
class TempDir {
  public:
    TempDir() {
        const char* base = std::getenv("TMPDIR");
        path_ = std::filesystem::path(base != nullptr ? base : "/tmp") /
                ("netlab_oms_ext_file_" + std::to_string(::getpid()) + "_" + std::to_string(counter_++));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() { std::error_code ec; std::filesystem::remove_all(path_, ec); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    std::string file(const std::string& name) const { return (path_ / name).string(); }

  private:
    std::filesystem::path path_;
    static inline int counter_ = 0;
};

std::string read_all(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// The two public fields, with the name owned by the test rather than by the reference's allocator.
struct Handle {
    // `opened` false leaves file_ptr null, which is the never-opened handle FILE_HANDLE_CHECK
    // rejects; `opened` true mirrors the first fopen Oms_Ext_File_Handle_Get does.
    explicit Handle(std::string path, bool opened = true) : name_(std::move(path)) {
        desc_.file_name = name_.data();
        desc_.file_ptr = opened ? std::fopen(name_.c_str(), "a") : nullptr;
        if (desc_.file_ptr != nullptr) std::fclose(desc_.file_ptr);
        // fclose does not clear it, and the reference relies on exactly that.
    }
    OmsT_Ext_File_Handle get() { return &desc_; }
    const std::string& name() const { return name_; }

  private:
    std::string name_;
    OmsT_Ext_File_Desc desc_{};
};

}  // namespace

TEST_CASE("Oms_Ext_File_Open appends, Write adds a line, Close releases it",
          "[refport][ex][extfile]") {
    const TempDir dir;
    Handle h(dir.file("run.gdf"));

    Oms_Ext_File_Open(h.get());                         // fopen (name, "a")
    REQUIRE(h.get()->file_ptr != nullptr);
    CHECK(std::string(Oms_Ext_File_Name_Get(h.get())) == h.name());

    Oms_Ext_File_Write(h.get(), "first\n");
    Oms_Ext_File_Write(h.get(), "second\n");
    Oms_Ext_File_Close(h.get());
    CHECK(read_all(h.name()) == "first\nsecond\n");

    // "a", not "w": a second Open keeps what is already there.
    Oms_Ext_File_Open(h.get());
    Oms_Ext_File_Write(h.get(), "third\n");
    Oms_Ext_File_Close(h.get());
    CHECK(read_all(h.name()) == "first\nsecond\nthird\n");
}

TEST_CASE("the handle check makes every entry point a no-op on a closed or null handle",
          "[refport][ex][extfile]") {
    // FILE_HANDLE_CHECK at :58 is `if (hndl == OPC_NIL || hndl->file_ptr == OPC_NIL) FOUT;`, so a
    // handle that was never opened is silently ignored rather than crashing -- including by
    // Name_Get, which answers OPC_NIL for it.
    const TempDir dir;
    Handle h(dir.file("never_opened.gdf"), /*opened=*/false);
    Oms_Ext_File_Open(h.get());                 // Open is guarded by the same check, so this is
    CHECK(h.get()->file_ptr == nullptr);        // a no-op too -- the one that surprises callers
    Oms_Ext_File_Write(h.get(), "ignored\n");
    Oms_Ext_File_Info_Append(h.get(), "ignored\n");
    Oms_Ext_File_Close(h.get());
    CHECK(Oms_Ext_File_Name_Get(h.get()) == nullptr);
    CHECK_FALSE(std::filesystem::exists(h.name()));

    Oms_Ext_File_Write(nullptr, "ignored\n");
    Oms_Ext_File_Close(nullptr);
}

TEST_CASE("Oms_Ext_File_Info_Append opens, writes and closes on its own",
          "[refport][ex][extfile]") {
    const TempDir dir;
    Handle h(dir.file("appended.gdf"));
    Oms_Ext_File_Open(h.get());
    Oms_Ext_File_Write(h.get(), "body\n");
    Oms_Ext_File_Close(h.get());

    // The handle's file_ptr is stale here, and Info_Append reopens the file itself.
    Oms_Ext_File_Info_Append(h.get(), "footer\n");
    CHECK(read_all(h.name()) == "body\nfooter\n");
}

TEST_CASE("FINDING K23: a line containing a percent sign is read as a format string",
          "[refport][ex][extfile][finding]") {
    // :232, :264, :318 and :414 each pass the CALLER'S string as fprintf's format argument. A model
    // writing a line that contains a percent sign therefore has that line reinterpreted. This case
    // uses `%%`, which is a defined conversion, so the test itself has no undefined behaviour --
    // and the result is still wrong: the file gets one percent sign where the model asked for two.
    // A line containing a single `%s` is undefined behaviour and is deliberately not written here.
    // Not patched (sim/AGENTS.md section 7); finding K23.
    const TempDir dir;
    Handle h(dir.file("percent.gdf"));
    Oms_Ext_File_Open(h.get());
    Oms_Ext_File_Write(h.get(), "utilisation 90%% of capacity\n");
    Oms_Ext_File_Close(h.get());
    CHECK(read_all(h.name()) == "utilisation 90% of capacity\n");   // asked for two, got one

    // And a line with no percent sign in it is passed through untouched, which is why the defect
    // has survived: every line the reference's own callers write happens not to contain one.
    Handle plain(dir.file("plain.gdf"));
    Oms_Ext_File_Open(plain.get());
    Oms_Ext_File_Write(plain.get(), "utilisation 0.9 of capacity\n");
    Oms_Ext_File_Close(plain.get());
    CHECK(read_all(plain.name()) == "utilisation 0.9 of capacity\n");
}

TEST_CASE("FINDING K28: prepending duplicates the file's last byte and renames the temporary over "
          "the last character of the name", "[refport][ex][extfile][finding]") {
    // Two defects in Oms_Ext_File_Info_Prepend, both at the same place:
    //   * `while (!feof (fp)) { fscanf (fp, "%c", &buffer); fprintf (out, "%c", buffer); }` -- the
    //     textbook feof misuse. feof only becomes true after a read has already failed, so the last
    //     iteration reprints the previous character. The copy is one byte longer than the original
    //     and ends with its last byte twice. It happens in BOTH loops, so a prepend duplicates the
    //     last byte once per pass.
    //   * `temp_filename [char_count - 1] = '$'` -- it OVERWRITES the name's last character rather
    //     than appending, so the temporary for "pre.gdf" is "pre.gd$". For a one-character name
    //     that is index 0, and for an empty name it is index -1, which is a write before the
    //     buffer; this product would stop there under AddressSanitizer rather than corrupt memory
    //     quietly, and this case does not drive it.
    // Not patched (sim/AGENTS.md section 7); finding K28.
    const TempDir dir;
    Handle h(dir.file("pre.gdf"));
    Oms_Ext_File_Open(h.get());
    Oms_Ext_File_Write(h.get(), "body\n");
    Oms_Ext_File_Close(h.get());
    REQUIRE(read_all(h.name()) == "body\n");

    Oms_Ext_File_Info_Prepend(h.get(), "header\n");

    // What it should be is "header\nbody\n". What it is has the final newline of the body twice:
    // once from the copy into the temporary, once from the copy back.
    CHECK(read_all(h.name()) == "header\nbody\n\n\n");
    // The temporary is removed, under the name with its last character replaced.
    CHECK_FALSE(std::filesystem::exists(dir.file("pre.gd$")));
}

TEST_CASE("Oms_Ext_File_Clear on a GDF the model directories do not hold clears nothing and returns",
          "[refport][ex][extfile]") {
    // ams_atm_call_control.pr.c:2279 clears "<scenario>-atm_vc_routes_dump" at INIT, every run.
    // The lookup (:392) is prg_tfile_path_get, and a run of this product has no model directories:
    // not found, the function returns (:394-399) without opening anything, as the reference does
    // for a scenario that has never dumped. Before src/prg_c_shim.cpp answered the lookup, this
    // aborted by name, and with it every document-built ATM switch at t = 0.
    char buf[16] = "untouched";
    CHECK(prg_tfile_path_get("atm_vc_routes_dump", PrgC_Tfile_Type_Gdf, buf, sizeof buf) == PrgC_Compcode_Failure);
    CHECK(std::string(buf) == "untouched");

    const TempDir dir;
    const auto cwd = std::filesystem::current_path();
    std::filesystem::current_path(dir.file(""));
    Oms_Ext_File_Clear(OMSC_EXT_FILE_PROJ_SCEN_NAME, "atm_vc_routes_dump", OMSC_EXT_FILE_GDF);
    Oms_Ext_File_Clear("scenario", "atm_vc_routes_dump", OMSC_EXT_FILE_GDF);
    const bool empty = std::filesystem::is_empty(dir.file(""));
    std::filesystem::current_path(cwd);
    CHECK(empty);
}
