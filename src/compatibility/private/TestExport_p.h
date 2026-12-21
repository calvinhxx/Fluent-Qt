#pragma once

#include "../LibraryExport.h"

// In-tree shared builds link these helpers from the test executables.
// Keep their declarations private and omit them from the production DLLs.
#if defined(FLUENT_QT_ENABLE_TEST_EXPORTS)
#define FLUENT_QT_TEST_EXPORT FLUENT_QT_EXPORT
#else
#define FLUENT_QT_TEST_EXPORT
#endif
