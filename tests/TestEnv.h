#pragma once
// Sets or clears (empty value) an environment variable of the test process.
#include <cstdlib>

inline void setTestEnv (const char* name, const char* value)
{
#ifdef _WIN32
    _putenv_s (name, value); // also updates the Win32 environment block
#else
    if (*value)
        setenv (name, value, 1);
    else
        unsetenv (name);
#endif
}
