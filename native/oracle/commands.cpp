// Linux-side reference command generator; this is test infrastructure, not the rebuilt app.
#include "StoredCommands.h"
#include <fstream>
#include <iostream>
int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "usage: mm-oracle-commands OUTPUT.bin\n"; return 2; }
    static_assert(sizeof(int) == 4 && sizeof(float) == 4);
    mm::StoredCommands commands;
    commands.AppendSceneCommand_ListObjects();
    rms::BinarySerializer serializer;
    commands.Store(serializer);
    const auto& bytes = serializer.buffer();
    std::ofstream out(argv[1], std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (!out) return 1;
    std::cout << "Wrote read-only ListObjects request: " << bytes.size() << " bytes\n";
}
