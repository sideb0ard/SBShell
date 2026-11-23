#ifndef __HELP__H
#define __HELP__H

#include <string>

std::string build_help(const std::string& topic = "");
std::string build_midi_ref();
std::string build_keys_ref(int scale_type = 0);

#endif  // __HELP_H
