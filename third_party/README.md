# third_party/

Single-header libraries, copied unchanged from their official releases. They
handle HTTP and JSON only; none of the graded algorithms are here.

| Library | Version | Files | License | Used by |
|---------|---------|-------|---------|---------|
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) | v0.18.3 | `httplib/httplib.h` | MIT (`httplib/LICENSE`) | `server/ApiServer.cpp` |
| [nlohmann/json](https://github.com/nlohmann/json) | v3.11.3 | `nlohmann/json.hpp` | MIT (`nlohmann/LICENSE.MIT`) | `server/JsonMapper`, `server/ApiController` |

Downloaded from the release tags on GitHub
(`raw.githubusercontent.com/yhirose/cpp-httplib/v0.18.3/httplib.h`,
`raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp`).
CMake adds this folder as a SYSTEM include directory, so warnings inside these
headers do not hide warnings in our code.
