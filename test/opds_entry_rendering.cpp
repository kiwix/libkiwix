/*
 * Copyright 2026 Hamazasp Avetisyan <hamik.avetisyan@gmail.com>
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

#include "../include/book.h"
#include "../include/library.h"
#include "../include/manager.h"
#include "../src/library_dumper.h"
#include "testing_tools.h"

namespace
{

using namespace kiwix;

Book createBook()
{
  Book book;
  book.setId("book-id");
  book.setTitle("Some Title");
  book.setDescription("Some Description");
  book.setLanguage("eng");
  book.setCreator("Some Creator");
  book.setPublisher("Some Publisher");
  book.setDate("2021-03-25");
  book.setName("some_name");
  book.setTags("tag1;tag2;_category:wikipedia");
  book.setFlavour("nopic");
  book.setArticleCount(42);
  book.setMediaCount(7);
  return book;
}

#define CORE_ENTRY_BODY \
    "    <id>urn:uuid:book-id</id>\n" \
    "    <title>Some Title</title>\n" \
    "    <updated>2021-03-25T00:00:00Z</updated>\n" \
    "    <summary>Some Description</summary>\n" \
    "    <language>eng</language>\n" \
    "    <name>some_name</name>\n" \
    "    <flavour>nopic</flavour>\n" \
    /* Book::getCategory() only reflects a "_category:" tag/attribute      */ \
    /* resolved during XML/OPDS parsing - it is not derived on the fly    */ \
    /* from setTags(), so a manually-constructed Book always reports an   */ \
    /* empty category here.                                              */ \
    "    <category></category>\n" \
    "    <tags>tag1;tag2;_category:wikipedia</tags>\n" \
    "    <articleCount>42</articleCount>\n" \
    "    <mediaCount>7</mediaCount>\n"

TEST(FullEntryOpdsTest, rendersCoreBookFields)
{
  const Book book = createBook();
  // No url and no contentAccessUrl were set, so neither the acquisition nor
  // the content <link> is rendered (see rendersAcquisitionLinkWhenUrlIsSet /
  // rendersUrlEncodedContentLinkWhenContentAccessUrlIsSet below for when
  // they are).
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", /*contentAccessUrl=*/"", /*contentId=*/"book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersTitleIdWhenSet)
{
  Book book = createBook();
  book.setTitleId("6f1d19d0-633f-087b-fb55-7ac324ff9baf");
  // The title ID element is only present for books that have one (see
  // CORE_ENTRY_BODY, used by the other tests, for its absence otherwise).
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    "    <id>urn:uuid:book-id</id>\n"
    "    <title>Some Title</title>\n"
    "    <updated>2021-03-25T00:00:00Z</updated>\n"
    "    <summary>Some Description</summary>\n"
    "    <language>eng</language>\n"
    "    <name>some_name</name>\n"
    "    <flavour>nopic</flavour>\n"
    "    <kiwix:titleid>6f1d19d0-633f-087b-fb55-7ac324ff9baf</kiwix:titleid>\n"
    "    <category></category>\n"
    "    <tags>tag1;tag2;_category:wikipedia</tags>\n"
    "    <articleCount>42</articleCount>\n"
    "    <mediaCount>7</mediaCount>\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

namespace
{

std::string entryWithPopularity(const std::string& popularity)
{
  return
    "  <entry>\n"
    "    <id>urn:uuid:book-id</id>\n"
    "    <title>Some Title</title>\n"
    "    <updated>2021-03-25T00:00:00Z</updated>\n"
    "    <summary>Some Description</summary>\n"
    "    <language>eng</language>\n"
    "    <name>some_name</name>\n"
    "    <flavour>nopic</flavour>\n"
    "    <kiwix:popularity>" + popularity + "</kiwix:popularity>\n"
    "    <category></category>\n"
    "    <tags>tag1;tag2;_category:wikipedia</tags>\n"
    "    <articleCount>42</articleCount>\n"
    "    <mediaCount>7</mediaCount>\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n";
}

} // unnamed namespace

TEST(FullEntryOpdsTest, rendersPopularityWhenSet)
{
  // The popularity element is only present for books that have one (see
  // CORE_ENTRY_BODY, used by the other tests, for its absence otherwise).
  Book book = createBook();
  book.setPopularity(46);
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
            entryWithPopularity("46"));

  // A popularity of 0 is a known popularity and must be rendered too
  book.setPopularity(0);
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
            entryWithPopularity("0"));
}

TEST(FullEntryOpdsTest, omitsDigestsWhenNoneIsSet)
{
  const Book book = createBook();
  // digests left at their default (empty) - not even an empty
  // <kiwix:zimdigests> element is rendered.
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersDigestWhenSet)
{
  Book book = createBook();
  book.setDigest(Book::DigestType::SHA256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <kiwix:zimdigests>\n"
    "      <kiwix:zimdigest type=\"sha256\">ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad</kiwix:zimdigest>\n"
    "    </kiwix:zimdigests>\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersOneDigestPerTypeInDigestTypeOrder)
{
  Book book = createBook();
  book.setDigest(Book::DigestType::SHA256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  book.setDigest(Book::DigestType::MD5, "8054ec08991a30dafea652998874ead9");
  book.setDigest(Book::DigestType::SHA1, "a9993e364706816aba3e25717850c26c9cd0d89d");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <kiwix:zimdigests>\n"
    "      <kiwix:zimdigest type=\"md5\">8054ec08991a30dafea652998874ead9</kiwix:zimdigest>\n"
    "      <kiwix:zimdigest type=\"sha1\">a9993e364706816aba3e25717850c26c9cd0d89d</kiwix:zimdigest>\n"
    "      <kiwix:zimdigest type=\"sha256\">ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad</kiwix:zimdigest>\n"
    "    </kiwix:zimdigests>\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, omitsAcquisitionLinkWhenUrlIsEmpty)
{
  const Book book = createBook();
  // url left at its default (empty).
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersAcquisitionLinkWhenUrlIsSet)
{
  Book book = createBook();
  book.setUrl(Book::AcquisitionLinkKind::DIRECT, "http://download.kiwix.org/zim/book.zim");
  book.setSize(123456);

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/x-zim\" href=\"http://download.kiwix.org/zim/book.zim\" length=\"123456\" />\n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersOneLinkPerAcquisitionLinkMimeType)
{
  Book book = createBook();
  book.setUrl(Book::AcquisitionLinkKind::DIRECT, "http://download.kiwix.org/zim/book.zim");
  book.setUrl(Book::AcquisitionLinkKind::META4, "http://download.kiwix.org/zim/book.zim.meta4");
  book.setUrl(Book::AcquisitionLinkKind::BITTORRENT, "http://download.kiwix.org/zim/book.zim.torrent");
  book.setSize(123456);

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/x-bittorrent\" href=\"http://download.kiwix.org/zim/book.zim.torrent\" length=\"123456\" />\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/metalink4+xml\" href=\"http://download.kiwix.org/zim/book.zim.meta4\" length=\"123456\" />\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/x-zim\" href=\"http://download.kiwix.org/zim/book.zim\" length=\"123456\" />\n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, escapesXmlSpecialCharsInAcquisitionLinkHref)
{
  // Magnet links (and any URL with a query string) contain '&', which must
  // be escaped for the entry to be well-formed XML.
  Book book = createBook();
  book.setUrl(Book::AcquisitionLinkKind::MAGNET, "magnet:?xt=urn:btih:abc&dn=book.zim&tr=udp://tracker.example.org:6969");
  book.setSize(123456);

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/x-magnet\" href=\"magnet:?xt=urn:btih:abc&amp;dn=book.zim&amp;tr=udp://tracker.example.org:6969\" length=\"123456\" />\n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, omitsContentLinkWhenContentAccessUrlIsEmpty)
{
  const Book book = createBook();
  // contentAccessUrl left at its default (empty).
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", /*contentAccessUrl=*/"", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersUrlEncodedContentLinkWhenContentAccessUrlIsSet)
{
  const Book book = createBook();
  // '/' is one of urlEncode()'s "harmless" characters (paths may legitimately
  // contain it) and passes through untouched, while ' ' and '#' do not.
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "http://root.location/content", "a/b c#d"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <link type=\"text/html\" href=\"http://root.location/content/a/b%20c%23d\" />\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersThumbnailLinkForBookIllustration)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>book-with-icon</id>
    <title>Book With Icon</title>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="/local/path/book.zim" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png;width=48;height=48;scale=1"
          href="/favicon.png" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "/local/path/library.opds"));
  const Book& book = lib->getBookById("book-with-icon");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-with-icon"),
    "  <entry>\n"
    "    <id>urn:uuid:book-with-icon</id>\n"
    "    <title>Book With Icon</title>\n"
    "    <updated>T00:00:00Z</updated>\n"
    "    <summary></summary>\n"
    "    <language></language>\n"
    "    <name></name>\n"
    "    <flavour></flavour>\n"
    "    <category></category>\n"
    "    <tags></tags>\n"
    "    <articleCount>0</articleCount>\n"
    "    <mediaCount>0</mediaCount>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"http://root.location/illustration/book-with-icon/?size=48\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>\n"
    "    <author>\n"
    "      <name></name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name></name>\n"
    "    </publisher>\n"
    "    <dc:issued>T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersIllustrationUrlDirectlyInFileDump)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>book-with-icon-url</id>
    <title>Book With Icon Url</title>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="/local/path/book.zim" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png;width=48;height=48;scale=1"
          href="/favicon.png" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "/local/path/library.opds"));
  const Book& book = lib->getBookById("book-with-icon-url");

  // isLiveCatalog=false (offline file dump): with an external url available,
  // the thumbnail link points straight at that url instead of the live
  // /illustration endpoint, which has no server behind it there.
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-with-icon-url",
                          /*localPath=*/"", /*isLiveCatalog=*/false),
    "  <entry>\n"
    "    <id>urn:uuid:book-with-icon-url</id>\n"
    "    <title>Book With Icon Url</title>\n"
    "    <updated>T00:00:00Z</updated>\n"
    "    <summary></summary>\n"
    "    <language></language>\n"
    "    <name></name>\n"
    "    <flavour></flavour>\n"
    "    <category></category>\n"
    "    <tags></tags>\n"
    "    <articleCount>0</articleCount>\n"
    "    <mediaCount>0</mediaCount>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"/favicon.png\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>\n"
    "    <author>\n"
    "      <name></name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name></name>\n"
    "    </publisher>\n"
    "    <dc:issued>T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, doesNotDownloadIllustrationDataForLinkBasedThumbnail)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>book-with-remote-icon</id>
    <title>Book With Remote Icon</title>
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png"
          href="http://127.0.0.1:1/unreachable-favicon.png" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "http://root.location"));
  const Book& book = lib->getBookById("book-with-remote-icon");
  ASSERT_EQ(book.getIllustrations().size(), 1U);

  kiwix::testing::CapturedStderr stderror;
  fullEntryOpds(book, "http://root.location", "", "book-with-remote-icon");

  // XXX This is a fragile way of testing the sought behaviour relying on the fact
  // that Book::Illustration::getData() prints to stderr if it tries to
  // download the thumbnail data. A more robust test would start an HTTP
  // server and check that no request has been made to it.
  EXPECT_EQ(std::string(stderror), "");
  EXPECT_TRUE(book.getIllustrations().at(0)->getData().empty());
}

TEST(FullEntryOpdsTest, roundTripsBase64ThumbnailDataThroughOPDSReadback)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>book-with-roundtrip-icon</id>
    <title>Book With Roundtrip Icon</title>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="/local/path/book.zim" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png;width=48;height=48;scale=1"
          href="data:image/png;base64,SGVsbG8sIFdvcmxkIQ==" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "/local/path/library.opds"));
  const Book& book = lib->getBookById("book-with-roundtrip-icon");
  ASSERT_EQ(book.getIllustrations().at(0)->getData(), "Hello, World!");

  const std::string rendered = fullEntryOpds(book, "http://root.location", "", "book-with-roundtrip-icon",
                                              /*localPath=*/"", /*isLiveCatalog=*/false);

  // Guards against the class of bug where the template puts whitespace (e.g.
  // a newline+indentation) around the base64 payload: base64_decode() stops
  // at the first non-base64 character rather than skipping it, so such
  // whitespace silently turns the decoded data into an empty string. A plain
  // golden-string comparison wouldn't catch this if the expected string were
  // updated to match a broken rendering, so decode the actual rendered
  // output through the real OPDS reader (Manager::readOpds()) instead.
  auto roundTripLib = Library::create();
  Manager roundTripManager(roundTripLib);
  ASSERT_TRUE(roundTripManager.readOpds("<feed>" + rendered + "</feed>", "http://root.location"));
  const Book& roundTrippedBook = roundTripLib->getBookById("book-with-roundtrip-icon");

  ASSERT_EQ(roundTrippedBook.getIllustrations().size(), 1U);
  EXPECT_EQ(roundTrippedBook.getIllustrations().at(0)->getData(), "Hello, World!");
}

TEST(FullEntryOpdsTest, rendersMultipleBase64Thumbnails)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>multi-icon-book</id>
    <title>Book With Multiple Icons</title>
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png;width=48;height=48;scale=1"
          href="data:image/png;base64,Zmlyc3QtdGh1bWJuYWls" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/jpeg;width=96;height=96;scale=1"
          href="data:image/jpeg;base64,c2Vjb25kLXRodW1ibmFpbA==" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "http://root.location"));
  const Book& book = lib->getBookById("multi-icon-book");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "multi-icon-book",
                           /*localPath=*/"", /*isLiveCatalog=*/false),
    "  <entry>\n"
    "    <id>urn:uuid:multi-icon-book</id>\n"
    "    <title>Book With Multiple Icons</title>\n"
    "    <updated>T00:00:00Z</updated>\n"
    "    <summary></summary>\n"
    "    <language></language>\n"
    "    <name></name>\n"
    "    <flavour></flavour>\n"
    "    <category></category>\n"
    "    <tags></tags>\n"
    "    <articleCount>0</articleCount>\n"
    "    <mediaCount>0</mediaCount>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"data:image/png;base64,Zmlyc3QtdGh1bWJuYWls\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"data:image/jpeg;base64,c2Vjb25kLXRodW1ibmFpbA==\"\n"
    "          type=\"image/jpeg;width=96;height=96;scale=1\"/>\n"
    "    <author>\n"
    "      <name></name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name></name>\n"
    "    </publisher>\n"
    "    <dc:issued>T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersMixedLinkAndBase64ThumbnailsInFileDump)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>mixed-icon-book</id>
    <title>Book With Mixed Icons</title>
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png"
          href="https://example.com/favicon.png" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/jpeg;width=48;height=48;scale=1"
          href="data:image/jpeg;base64,Zmlyc3QtdGh1bWJuYWls" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "http://root.location"));
  const Book& book = lib->getBookById("mixed-icon-book");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "mixed-icon-book",
                           /*localPath=*/"", /*isLiveCatalog=*/false),
    "  <entry>\n"
    "    <id>urn:uuid:mixed-icon-book</id>\n"
    "    <title>Book With Mixed Icons</title>\n"
    "    <updated>T00:00:00Z</updated>\n"
    "    <summary></summary>\n"
    "    <language></language>\n"
    "    <name></name>\n"
    "    <flavour></flavour>\n"
    "    <category></category>\n"
    "    <tags></tags>\n"
    "    <articleCount>0</articleCount>\n"
    "    <mediaCount>0</mediaCount>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"https://example.com/favicon.png\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"data:image/jpeg;base64,Zmlyc3QtdGh1bWJuYWls\"\n"
    "          type=\"image/jpeg;width=48;height=48;scale=1\"/>\n"
    "    <author>\n"
    "      <name></name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name></name>\n"
    "    </publisher>\n"
    "    <dc:issued>T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, omitsDataUriThumbnailForEmbeddedOnlyIllustrationInLiveCatalog)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed>
  <entry>
    <id>book-with-embedded-icon</id>
    <title>Book With Embedded Icon</title>
    <link rel="http://opds-spec.org/acquisition/open-access"
          type="application/x-zim"
          href="/local/path/book.zim" />
    <link rel="http://opds-spec.org/image/thumbnail"
          type="image/png;width=48;height=48;scale=1"
          href="data:image/png;base64,AAAA" />
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "/local/path/library.opds"));
  const Book& book = lib->getBookById("book-with-embedded-icon");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-with-embedded-icon"),
    "  <entry>\n"
    "    <id>urn:uuid:book-with-embedded-icon</id>\n"
    "    <title>Book With Embedded Icon</title>\n"
    "    <updated>T00:00:00Z</updated>\n"
    "    <summary></summary>\n"
    "    <language></language>\n"
    "    <name></name>\n"
    "    <flavour></flavour>\n"
    "    <category></category>\n"
    "    <tags></tags>\n"
    "    <articleCount>0</articleCount>\n"
    "    <mediaCount>0</mediaCount>\n"
    "    <link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"http://root.location/illustration/book-with-embedded-icon/?size=48\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>\n"
    "    <author>\n"
    "      <name></name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name></name>\n"
    "    </publisher>\n"
    "    <dc:issued>T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, omitsLocalPathAcquisitionLinkWhenEmpty)
{
  const Book book = createBook();
  // localPath left at its default ("") - mirrors how OPDSDumper calls this
  // function for the live HTTP catalog, which must never leak a local path.
  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersLocalPathAcquisitionLinkWhenSet)
{
  Book book = createBook();
  book.setSize(123456);
  EXPECT_EQ(fullEntryOpds(book, /*rootLocation=*/"", "", "book-id",
                          /*localPath=*/"/local/path/book.zim"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" href=\"/local/path/book.zim\" type=\"application/x-zim\" length=\"123456\"/>\n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, rendersBothAcquisitionLinksWhenUrlAndLocalPathAreSet)
{
  Book book = createBook();
  book.setUrl(Book::AcquisitionLinkKind::DIRECT, "http://download.kiwix.org/zim/book.zim");
  book.setSize(123456);

  EXPECT_EQ(fullEntryOpds(book, /*rootLocation=*/"", "", "book-id",
                          /*localPath=*/"/local/path/book.zim"),
    "  <entry>\n"
    CORE_ENTRY_BODY
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" type=\"application/x-zim\" href=\"http://download.kiwix.org/zim/book.zim\" length=\"123456\" />\n"
    "    <link rel=\"http://opds-spec.org/acquisition/open-access\" href=\"/local/path/book.zim\" type=\"application/x-zim\" length=\"123456\"/>\n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, specialCharactersInBookMetadataAreEscaped)
{
  Book book = createBook();
  book.setTitle("Q&A <Tricky> \"Title\"");
  book.setDescription("Ideas & \"quotes\" <tags>");

  EXPECT_EQ(fullEntryOpds(book, "http://root.location", "", "book-id"),
    "  <entry>\n"
    "    <id>urn:uuid:book-id</id>\n"
    "    <title>Q&amp;A &lt;Tricky&gt; &quot;Title&quot;</title>\n"
    "    <updated>2021-03-25T00:00:00Z</updated>\n"
    "    <summary>Ideas &amp; &quot;quotes&quot; &lt;tags&gt;</summary>\n"
    "    <language>eng</language>\n"
    "    <name>some_name</name>\n"
    "    <flavour>nopic</flavour>\n"
    "    <category></category>\n"
    "    <tags>tag1;tag2;_category:wikipedia</tags>\n"
    "    <articleCount>42</articleCount>\n"
    "    <mediaCount>7</mediaCount>\n"
    "    <author>\n"
    "      <name>Some Creator</name>\n"
    "    </author>\n"
    "    <publisher>\n"
    "      <name>Some Publisher</name>\n"
    "    </publisher>\n"
    "    <dc:issued>2021-03-25T00:00:00Z</dc:issued>\n"
    "    \n"
    "  </entry>\n"
  );
}

TEST(FullEntryOpdsTest, escapesXmlSpecialCharsInCategory)
{
  auto lib = Library::create();
  Manager manager(lib);
  const char sampleOpds[] = R"(
<feed xmlns="http://www.w3.org/2005/Atom">
  <entry>
    <id>book-with-special-cat</id>
    <title>Special Category Book</title>
    <category>Science &amp; Technology &lt;Special&gt; &quot;Books&quot;</category>
  </entry>
</feed>
)";
  ASSERT_TRUE(manager.readOpds(sampleOpds, "/local/path/library.opds"));
  const Book& book = lib->getBookById("book-with-special-cat");
  ASSERT_EQ(book.getCategory(), "Science & Technology <Special> \"Books\"");

  const auto xml = fullEntryOpds(book, "http://root.location", "", "book-with-special-cat");
  EXPECT_NE(xml.find("    <category>Science &amp; Technology &lt;Special&gt; &quot;Books&quot;</category>\n"), std::string::npos);
}

#undef CORE_ENTRY_BODY

} // unnamed namespace
