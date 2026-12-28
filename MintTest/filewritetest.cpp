/*
 * Copyright 2020 Martin Sandiford
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to: Free Software Foundation
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
 */

#ifndef WIN32

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include "filewrite.h"

#include "gtest/gtest.h"

namespace fs = std::filesystem;

namespace {
    class FileWrite : public ::testing::Test {
    protected:
        void SetUp() override {
            std::string name = (fs::temp_directory_path() / "minttest.XXXXXX").string();
            ASSERT_NE(nullptr, ::mkdtemp(&name[0]));
            _dir = name;
            _file = (_dir / "file.txt").string();
        } // SetUp

        void TearDown() override {
            if (!_dir.empty()) {
                ::chmod(_dir.c_str(), 0700);
                fs::remove_all(_dir);
            } // if
        } // TearDown

        static std::string slurp(const std::string& name) {
            std::ifstream in(name, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {});
        } // slurp

        static mode_t mode(const std::string& name) {
            struct stat st;
            return ::stat(name.c_str(), &st) == 0 ? (st.st_mode & 07777) : 0;
        } // mode

        // Number of directory entries, to check for stray temporary files
        long entries() const {
            return std::distance(fs::directory_iterator(_dir), fs::directory_iterator());
        } // entries

        fs::path _dir;
        std::string _file;
    }; // FileWrite

    // Make writes past "limit" bytes fail with EFBIG, much like a full disk
    class FileSizeLimit {
    public:
        explicit FileSizeLimit(rlim_t limit) {
            _old_handler = std::signal(SIGXFSZ, SIG_IGN);
            ::getrlimit(RLIMIT_FSIZE, &_old);
            struct rlimit rl = _old;
            rl.rlim_cur = limit;
            ::setrlimit(RLIMIT_FSIZE, &rl);
        }
        ~FileSizeLimit() {
            ::setrlimit(RLIMIT_FSIZE, &_old);
            std::signal(SIGXFSZ, _old_handler);
        }
    private:
        struct rlimit _old;
        void (*_old_handler)(int);
    }; // FileSizeLimit
} // namespace

TEST_F(FileWrite, creates_new_file) {
    EXPECT_EQ(0, writeFile(_file, "hello\n"));
    EXPECT_EQ("hello\n", slurp(_file));
    EXPECT_EQ(1, entries());
}

TEST_F(FileWrite, replaces_file_and_keeps_mode) {
    ASSERT_EQ(0, writeFile(_file, "a longer original"));
    ASSERT_EQ(0, ::chmod(_file.c_str(), 0751));
    EXPECT_EQ(0, writeFile(_file, "new"));
    EXPECT_EQ("new", slurp(_file));
    EXPECT_EQ(0751, mode(_file));
    EXPECT_EQ(1, entries());
}

TEST_F(FileWrite, failed_write_keeps_original) {
    ASSERT_EQ(0, writeFile(_file, "original"));
    const std::string big(100000, 'x');
    int err;
    {
        FileSizeLimit limit(4096);
        err = writeFile(_file, MintString(big.data(), big.size()));
    }
    EXPECT_EQ(EFBIG, err);
    EXPECT_EQ("original", slurp(_file));
    EXPECT_EQ(1, entries());
}

TEST_F(FileWrite, failed_write_of_new_file_is_reported) {
    const std::string big(100000, 'x');
    int err;
    {
        FileSizeLimit limit(4096);
        err = writeFile(_file, MintString(big.data(), big.size()));
    }
    EXPECT_EQ(EFBIG, err);
}

TEST_F(FileWrite, follows_symbolic_link) {
    const std::string link = (_dir / "link").string();
    ASSERT_EQ(0, writeFile(_file, "original"));
    fs::create_symlink("file.txt", link);
    EXPECT_EQ(0, writeFile(link, "new"));
    EXPECT_TRUE(fs::is_symlink(link));
    EXPECT_EQ("new", slurp(_file));
}

TEST_F(FileWrite, preserves_hard_link) {
    const std::string link = (_dir / "link").string();
    ASSERT_EQ(0, writeFile(_file, "original"));
    fs::create_hard_link(_file, link);
    EXPECT_EQ(0, writeFile(_file, "new"));
    EXPECT_EQ("new", slurp(link));
}

TEST_F(FileWrite, refuses_read_only_file) {
    if (::geteuid() == 0) {
        GTEST_SKIP() << "root ignores permissions";
    } // if
    ASSERT_EQ(0, writeFile(_file, "original"));
    ASSERT_EQ(0, ::chmod(_file.c_str(), 0444));
    EXPECT_EQ(EACCES, writeFile(_file, "new"));
    EXPECT_EQ("original", slurp(_file));
}

TEST_F(FileWrite, writes_in_unwritable_directory) {
    ASSERT_EQ(0, writeFile(_file, "original"));
    ASSERT_EQ(0, ::chmod(_dir.c_str(), 0500));
    EXPECT_EQ(0, writeFile(_file, "new"));
    EXPECT_EQ("new", slurp(_file));
}

TEST_F(FileWrite, writes_to_device) {
    EXPECT_EQ(0, writeFile("/dev/null", "text"));
    EXPECT_TRUE(fs::is_character_file("/dev/null"));
}

TEST_F(FileWrite, reports_missing_directory) {
    EXPECT_EQ(ENOENT, writeFile((_dir / "missing" / "file").string(), "text"));
}

#endif

// EOF
