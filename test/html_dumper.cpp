/*
 * Copyright 2026 Daniel Osipov <daniel.osipov@tum.de>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * is provided AS IS, WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, and
 * NON-INFRINGEMENT.  See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
 *
 */

#include "gtest/gtest.h"

#include "../include/library.h"
#include "../include/manager.h"
#include "../include/name_mapper.h"
#include "../src/html_dumper.h"
#include "../src/tools/stringTools.h"

namespace
{

TEST(HTMLDumper, humanFriendlyCategoryTitles)
{
  const std::string opdsFeed = R"(<?xml version="1.0" encoding="UTF-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <entry>
    <id>urn:uuid:book1-id</id>
    <title>First Book</title>
    <language>eng</language>
    <category>stack_exchange</category>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="http://example.com/book1.zim" length="1024" />
  </entry>
  <entry>
    <id>urn:uuid:book2-id</id>
    <title>Second Book</title>
    <language>eng</language>
    <category>open source</category>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="http://example.com/book2.zim" length="1024" />
  </entry>
</feed>
)";

  auto lib = kiwix::Library::create();
  kiwix::Manager manager(lib);
  ASSERT_TRUE(manager.readOpds(opdsFeed, ""));

  kiwix::IdNameMapper nameMapper;
  kiwix::HTMLDumper dumper(lib.get(), &nameMapper);
  dumper.setRootLocation("");
  dumper.setLibraryId("test-library-id");

  const std::string html = dumper.dumpPlainHTML(kiwix::Filter());
  EXPECT_TRUE(kiwix::contains(
    html,
    "<option value=\"stack_exchange\">Stack exchange</option>"
  ));
  EXPECT_TRUE(kiwix::contains(
    html,
    "<option value=\"open source\">Open source</option>"
  ));
}

} // unnamed namespace
