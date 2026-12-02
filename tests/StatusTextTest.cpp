#include "core/StatusText.h"

#include <gtest/gtest.h>

using namespace kevc;

TEST(StatusText, OneErrorIsNotOneErrors) {
    EXPECT_EQ(statustext::counted(1, "error"), "1 error");
    EXPECT_EQ(statustext::counted(0, "error"), "0 errors");
    EXPECT_EQ(statustext::counted(2, "warning"), "2 warnings");
    EXPECT_EQ(statustext::counted(1, "warning"), "1 warning");
}

TEST(StatusText, CursorPosition) {
    EXPECT_EQ(statustext::cursor(12, 5, 0), "Ln 12, Col 5");
    EXPECT_EQ(statustext::cursor(1, 1, 34), "Ln 1, Col 1 (34 selected)");
}

TEST(StatusText, ProjectChip) {
    EXPECT_EQ(statustext::projectChip("cppapp", "C++ · CMake", "Release"), "cppapp · C++ · CMake · Release");
    EXPECT_EQ(statustext::projectChip("shop", "SvelteKit", "pnpm"), "shop · SvelteKit · pnpm");
    EXPECT_EQ(statustext::projectChip("page", "TypeScript"), "page · TypeScript"); // no package.json
    EXPECT_EQ(statustext::projectChip("notes", ""), "notes · Folder");
    EXPECT_EQ(statustext::projectChip("", ""), ""); // nothing open: no chip
}
