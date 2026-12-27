// Fixed in PCC 86be3ab9a5 (before 0.5.5).
// fopen with "a" or "ab" must keep what the file holds, and write at its end (ISO C 7.21.5.3). MicroPython's
// tests/io open data/file1 with "ab" and close it again without writing, and the file was empty afterwards.
//
// Expected output:
//   a: abcdef
//   ab, nothing written: abcdef
//   a+: : abcdefghi
//   read back from the start: abcdefghi
// Panos, PCC 0.5.4: "def", "" and "ghi": each fopen with "a" empties the file first.

#include <stdio.h>
#include <string.h>

static void show(const char *label, const char *name) {
    char text[64] = "";
    FILE *f = fopen(name, "rb");
    size_t n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    text[n] = 0;
    if (f) {
        fclose(f);
    }
    printf("%s: %s\n", label, f ? text : "(can't open)");
}

int main(void) {
    const char *name = "append";
    FILE *f = fopen(name, "w");
    fputs("abc", f);
    fclose(f);

    f = fopen(name, "a");
    fputs("def", f);
    fclose(f);
    show("a", name);

    f = fopen(name, "ab");
    fclose(f);
    show("ab, nothing written", name);

    f = fopen(name, "a+");
    fputs("ghi", f);
    fseek(f, 0, SEEK_SET);
    char text[64] = "";
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    text[n] = 0;
    fclose(f);
    printf("a+: ");
    show("", name);
    printf("read back from the start: %s\n", text);
    remove(name);
    return 0;
}
