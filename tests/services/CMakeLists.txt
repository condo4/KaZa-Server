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
project(tst_services LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Qml Sql Test)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set(PROTO ${CMAKE_CURRENT_SOURCE_DIR}/../../protocol)

add_executable(tst_services
    tst_services.cpp
    ${SRC}/kzparam.cpp ${SRC}/kzservice.cpp ${SRC}/kazaelement.cpp ${SRC}/kzservicerequest.cpp ${SRC}/kazaservicemanager.cpp
    ${PROTO}/kazaprotocol.cpp
)
target_include_directories(tst_services PRIVATE ${SRC} ${PROTO})
target_link_libraries(tst_services PRIVATE Qt6::Core Qt6::Network Qt6::Qml Qt6::Sql Qt6::Test)

enable_testing()
add_test(NAME tst_services COMMAND tst_services)
