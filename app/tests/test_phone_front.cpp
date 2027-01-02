// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test of src/phone_front.hpp (Phone to front: Always / At start / Never) and src/aa_step.hpp (the status line's steps).
#include <assert.h>
#include <sys/stat.h>
#include <string>
#include "../src/phone_front.hpp"
#include "../src/aa_step.hpp"

static std::string text(const char* p) {
    char b[200]; FILE* f = fopen(p, "r"); assert(f); const size_t n = fread(b, 1, sizeof b, f); fclose(f); return std::string(b, n);
}
int main() {
    nbt::PhoneFront f;
    assert(f.begins("", true, false, 0) && f.begins("", false, false, 0) && f.begins("what", false, false, 0));   // Always
    assert(f.begins("start", true, false, 0) && !f.begins("start", false, false, 0));
    assert(!f.begins("never", true, false, 0) && f.begins("never", false, true, 0));      // Open was pressed
    f.ended(true, 1000); assert(f.begins("never", false, false, 61000));                  // the link broke under the picture
    assert(!f.begins("never", false, false, 61000));                                      // once
    f.ended(true, 1000); assert(!f.begins("start", false, false, 61001));
    f.ended(false, 1000); assert(!f.begins("never", false, false, 2000));                 // it was in the background
    f.ended(true, 0xFFFFFFF0u); assert(f.begins("never", false, false, 100));             // the clock turns over

    const char* p = "/tmp/test_phone_front.step";
    unlink(p); assert(!nbt::PhoneFront::askedSince(p, 5000));                            // the menu's Open
    { FILE* o = fopen(p, "w"); assert(o); fclose(o); } assert(!nbt::PhoneFront::askedSince(p, 5000));
    { FILE* o = fopen(p, "w"); assert(o); fprintf(o, "4294967000\n"); fclose(o); }
    assert(nbt::PhoneFront::askedSince(p, 100) && nbt::PhoneFront::askedSince(p, 299000) && !nbt::PhoneFront::askedSince(p, 300000));
    unlink(p); unsetenv("NBT_STEP_FILE"); nbt::aaStep("x"); assert(access(p, F_OK) != 0);
    setenv("NBT_STEP_FILE", p, 1);
    nbt::aaStep("Android Auto: securing the connection");
    std::string s = text(p); unsigned ms = 0; char w[80];
    assert(s.size() == 80 && sscanf(s.c_str(), "%u %79[^\n]", &ms, w) == 2 && !strcmp(w, "Android Auto: securing the connection"));
    nbt::aaStep(""); s = text(p);
    assert(s.size() == 80 && s.find("Auto") == std::string::npos && s[s.find('\n') - 1] == ' ');
    nbt::aaStep(std::string(300, 'y').c_str()); assert(text(p).size() == 80 && text(p)[79] == '\n');
    unlink(p);
    printf("phone front: OK\n");
    return 0;
}
