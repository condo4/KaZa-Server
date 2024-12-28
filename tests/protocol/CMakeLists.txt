# Copyright (C) 2026 Fabien Proriol <fabien.proriol@kazoe.org>
#
# This file is part of KaZa-Server.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# KaZa-Server is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# KaZa-Server is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

cmake_minimum_required(VERSION 3.16)
project(tst_kazaprotocol LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Test)

add_executable(tst_kazaprotocol
    tst_kazaprotocol.cpp
    ../../protocol/kazaprotocol.cpp
    ../../protocol/kazaprotocol.h
)
target_include_directories(tst_kazaprotocol PRIVATE ../../protocol)
target_link_libraries(tst_kazaprotocol PRIVATE Qt6::Core Qt6::Network Qt6::Test)

enable_testing()
add_test(NAME tst_kazaprotocol COMMAND tst_kazaprotocol)
