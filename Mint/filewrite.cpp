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

#include "filewrite.h"

#include <cerrno>

#ifdef WIN32
# include <fstream>
#else
# include <climits>
# include <cstdio>
# include <cstdlib>
# include <fcntl.h>
# include <sys/stat.h>
# include <unistd.h>
#endif

#ifdef WIN32

int writeFile(const std::string& file_name, const MintString& text) {
    errno = 0;
    std::ofstream out(file_name.c_str(), std::ios::binary);
    if (out.good()) {
        std::copy(text.cbegin(), text.cend(), std::ostreambuf_iterator<char>(out));
        out.close();
    } // if
    return out.good() ? 0 : (errno ? errno : EIO);
} // writeFile

#else

namespace {
    // Write everything, flush to disk if "sync", and close "fd".
    int writeAndClose(int fd, const MintString& text, bool sync) {
        int err = 0;
        const std::string data(text.cbegin(), text.cend());
        std::size_t done = 0;
        while (!err && done < data.size()) {
            // Some systems reject single writes larger than INT_MAX
            std::size_t chunk = std::min<std::size_t>(data.size() - done, 1 << 30);
            ssize_t n = ::write(fd, data.data() + done, chunk);
            if (n >= 0) {
                done += n;
            } else if (errno != EINTR) {
                err = errno;
            } // else if
        } // while
        // Not all file systems support fsync
        if (!err && sync && ::fsync(fd) != 0 && errno != EINVAL && errno != ENOTSUP) {
            err = errno;
        } // if
        if (::close(fd) != 0 && !err && errno != EINTR) {
            err = errno;
        } // if
        return err;
    } // writeAndClose

    int writeInPlace(const std::string& file_name, const MintString& text) {
        int fd = ::open(file_name.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        return (fd < 0) ? errno : writeAndClose(fd, text, false);
    } // writeInPlace

    // Try to replace the existing file "path", which has status "st", by
    // writing a temporary file alongside it and renaming.  "replaceable" is
    // set to false, and "path" is untouched, if this can't be done.
    int writeAndRename(const std::string& path, const struct stat& st,
                       const MintString& text, bool& replaceable) {
        std::string temp = path + ".XXXXXX";
        int fd = ::mkstemp(&temp[0]);
        if (fd < 0) {
            replaceable = (errno != EACCES && errno != EPERM && errno != ENAMETOOLONG);
            return errno;
        } // if
        // The group may have come from the directory.  Mode is set after
        // group, as changing the group can clear mode bits.
        struct stat temp_st;
        if (::fstat(fd, &temp_st) != 0
            || (temp_st.st_gid != st.st_gid && ::fchown(fd, -1, st.st_gid) != 0)
            || ::fchmod(fd, st.st_mode & 07777) != 0) {
            int err = errno;
            ::close(fd);
            ::unlink(temp.c_str());
            replaceable = false;
            return err;
        } // if
        int err = writeAndClose(fd, text, true);
        if (!err && ::rename(temp.c_str(), path.c_str()) != 0) {
            err = errno;
        } // if
        if (err) {
            ::unlink(temp.c_str());
        } // if
        return err;
    } // writeAndRename
} // namespace

int writeFile(const std::string& file_name, const MintString& text) {
    struct stat st;
    if (::stat(file_name.c_str(), &st) == 0) {
        // Renaming would sidestep the permissions on a read-only file
        if (::access(file_name.c_str(), W_OK) != 0) {
            return errno;
        } // if
        if (S_ISREG(st.st_mode) && st.st_nlink == 1 && st.st_uid == ::geteuid()) {
            // Follow symbolic links so that we replace the file, not the link
            char *real = ::realpath(file_name.c_str(), nullptr);
            if (real) {
                const std::string path(real);
                std::free(real);
                bool replaceable = true;
                int err = writeAndRename(path, st, text, replaceable);
                if (replaceable) {
                    return err;
                } // if
            } // if
        } // if
    } // if
    return writeInPlace(file_name, text);
} // writeFile

#endif

// EOF
