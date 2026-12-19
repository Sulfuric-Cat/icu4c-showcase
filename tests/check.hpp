// Minimal test support, so the tests need no third-party framework.
//
//   CHECK(condition);
//   CHECK_EQ(actual, expected);      // prints both values on failure
//   int main() { ...; return check::result(); }
//
// A failed check is reported and counted; the test keeps running so one run
// shows every failure.
#pragma once

#include <cstdio>
#include <sstream>
#include <string>

namespace check {

inline int failures = 0;
inline int checks = 0;

inline void that(bool ok, const char* expression, const char* file, int line) {
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("%s(%d): CHECK failed: %s\n", file, line, expression);
    }
}

template <typename A, typename B>
void equal(const A& actual, const B& expected, const char* actual_text, const char* expected_text,
           const char* file, int line) {
    ++checks;
    if (!(actual == expected)) {
        ++failures;
        std::ostringstream message;
        message << file << "(" << line << "): CHECK_EQ failed: " << actual_text << " == " << expected_text
                << "\n    actual:   " << actual << "\n    expected: " << expected << "\n";
        std::fputs(message.str().c_str(), stdout);
    }
}

inline int result() {
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

}  // namespace check

#define CHECK(condition) ::check::that(static_cast<bool>(condition), #condition, __FILE__, __LINE__)
#define CHECK_EQ(actual, expected) ::check::equal((actual), (expected), #actual, #expected, __FILE__, __LINE__)
