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

#ifndef _FILEWRITE_H
#define _FILEWRITE_H

#include <string>

#include "mintstring.h"

// Write "text" to file "file_name", replacing any existing contents.
//
// Where possible, an existing file is replaced atomically, so that its old
// contents survive if the write fails.  Where that can't be done without
// changing the nature of the file (devices, hard links, files owned by
// someone else, unwritable directories), it is overwritten in place.
//
// Returns: 0 if successful, otherwise an errno value.
int writeFile(const std::string& file_name, const MintString& text);

#endif // _FILEWRITE_H

// EOF
