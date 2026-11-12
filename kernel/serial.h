#pragma once

namespace serial {
void init();               // set up COM1 (idea 5)
void putc(char c);         // send one character, waiting until ready (ideas 6–7)
void write(const char* s); // send a whole string
}
