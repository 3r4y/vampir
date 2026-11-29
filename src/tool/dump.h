#ifndef VAMPIR_TOOL_DUMP_H_
#define VAMPIR_TOOL_DUMP_H_

#include <string>

namespace tool {

// Writes every live UObject as "[index] {address} ClassName Outer.Name" and
// returns a one-line summary for the menu.
std::string DumpObjects(const char* path);

// Writes the resolved FNamePool entries the object walk touched.
std::string DumpNames(const char* path);

}  // namespace tool

#endif  // VAMPIR_TOOL_DUMP_H_
