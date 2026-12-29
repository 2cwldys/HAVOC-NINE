// H9: forced into every source file of a Visual Studio build (reTS/CMakeLists.txt). H9_HEADERS is one number over all headers of the tree: a file
// compiled with other headers than its neighbours cannot be linked with them ("mismatch detected for 'H9 headers'", LNK2038). An old object that calls
// the wrong function of a class whose header has changed since ended the game when an inventory was opened (2026-12-29).
#pragma once
#if defined(_MSC_VER) && defined(H9_HEADERS)
#pragma detect_mismatch("H9 headers", H9_HEADERS)
#endif
