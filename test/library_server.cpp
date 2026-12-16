
#include <limits>

#define CPPHTTPLIB_ZLIB_SUPPORT 1
#include "./httplib.h"
#include "gtest/gtest.h"

#define SERVER_PORT 8001
#include "server_testing_tools.h"

#include "testing_tools.h"
using namespace kiwix::testing;

#include "../src/tools/stringTools.h"

////////////////////////////////////////////////////////////////////////////////
// Testing of the library-related functionality of the server
////////////////////////////////////////////////////////////////////////////////

class LibraryServerTest : public ::testing::TestWithParam<std::string>
{
protected:
  std::unique_ptr<ZimFileServer>   zfs1_;

  const int PORT = 8002;

protected:
  std::string catalogEndpointVersion() const { return GetParam(); }

  void resetServer(ZimFileServer::Cfg cfg) {
    zfs1_.reset();
    zfs1_.reset(new ZimFileServer(PORT, cfg, "./test/library.opds"));
  }

  void resetServer(ZimFileServer::Options options, std::string contentServerUrl="") {
    ZimFileServer::Cfg cfg(options);
    cfg.contentServerUrl = contentServerUrl;
    resetServer(cfg);
  }

  void SetUp() override {
    zfs1_.reset(new ZimFileServer(PORT, ZimFileServer::DEFAULT_OPTIONS, "./test/library.opds"));
  }

  void TearDown() override {
    zfs1_.reset();
  }

  ZimFileServer::Response getFromCatalogEndpoint(const std::string& suburl) const
  {
    const auto root = kiwix::urlEncode(zfs1_->cfg.root);
    const auto v = catalogEndpointVersion();
    const auto url =  root + "/catalog/" + v + "/" + suburl;
    return zfs1_->GET(url.c_str());
  }
};

#include "./expected_output/library_server.h"

#define TEST_CATALOG_ENDPOINT(SUBURL, EXPECTED_OUTPUT)           \
  {                                                              \
  const auto r = getFromCatalogEndpoint(SUBURL);                 \
  EXPECT_EQ(r->status, 200);                                     \
  EXPECT_EQ(maskVariableOPDSFeedData(r->body), EXPECTED_OUTPUT); \
  }

INSTANTIATE_TEST_CASE_P(ByCatalogEndpointVersion, LibraryServerTest,
    ::testing::Values("v2", "v3"));

TEST_P(LibraryServerTest, catalog_root)
{
  TEST_CATALOG_ENDPOINT("root.xml", EO(CATALOG_ROOT));
}

TEST_P(LibraryServerTest, catalog_searchdescription_xml)
{
  TEST_CATALOG_ENDPOINT("searchdescription.xml", EO(CATALOG_SEARCHDESCRIPTION));
}

TEST_P(LibraryServerTest, catalog_categories)
{
  TEST_CATALOG_ENDPOINT("categories", EO(CATALOG_CATEGORIES));
}

TEST_P(LibraryServerTest, catalog_languages)
{
  TEST_CATALOG_ENDPOINT("languages", EO(CATALOG_LANGUAGES));
}

TEST_P(LibraryServerTest, catalog_entries)
{
  TEST_CATALOG_ENDPOINT("entries",
    CATALOG_ENTRIES_PREAMBLE("")
    "  <title>All Entries</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    EO(RAY_CHARLES_OPDS_ENTRY)
    EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
}

TEST_P(LibraryServerTest, catalog_entries_catalog_only_mode)
{
  const std::string contentServerUrl = "https://demo.kiwix.org";
  const auto fixContentLinks = [=](std::string s) -> std::string {
    s = replace(s, "/ROOT%23%3F/content", contentServerUrl + "/content");
    return s;
  };
  resetServer(ZimFileServer::CATALOG_ONLY_MODE, contentServerUrl);

  const std::string expectedOPDS =
    CATALOG_ENTRIES_PREAMBLE("")
    "  <title>All Entries</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "\n"
    + fixContentLinks(EO(CHARLES_RAY_OPDS_ENTRY))
    + fixContentLinks(EO(INACCESSIBLEZIMFILE_OPDS_ENTRY))
    + fixContentLinks(EO(RAY_CHARLES_OPDS_ENTRY))
    + fixContentLinks(EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)) +
    "</feed>\n";

  TEST_CATALOG_ENDPOINT("entries", expectedOPDS);

  { // test with empty rootLocation
    const auto fixRoot = [=](std::string s) -> std::string {
      return replace(s, "/ROOT%23%3F/", "/");
    };

    ZimFileServer::Cfg serverCfg;
    serverCfg.root = "";
    serverCfg.options = ZimFileServer::CATALOG_ONLY_MODE;
    serverCfg.contentServerUrl = contentServerUrl;
    resetServer(serverCfg);

    TEST_CATALOG_ENDPOINT("entries", fixRoot(expectedOPDS));
  }
}

TEST_P(LibraryServerTest, catalog_entries_filtered_by_range)
{
  {
    TEST_CATALOG_ENDPOINT("entries?start=1",
      CATALOG_ENTRIES_PREAMBLE("?start=1")
      "  <title>Filtered Entries (start=1)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>3</totalResults>\n"
      "  <startIndex>1</startIndex>\n"
      "  <itemsPerPage>2</itemsPerPage>\n"
      EO(RAY_CHARLES_OPDS_ENTRY)
      EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    // count=-1 disables the limit on the number of results
    TEST_CATALOG_ENDPOINT("entries?count=-1",
      CATALOG_ENTRIES_PREAMBLE("?count=-1")
      "  <title>Filtered Entries (count=-1)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>3</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>3</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      EO(RAY_CHARLES_OPDS_ENTRY)
      EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    // count=0 returns 0 results
    TEST_CATALOG_ENDPOINT("entries?count=0",
      CATALOG_ENTRIES_PREAMBLE("?count=0")
      "  <title>Filtered Entries (count=0)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>3</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>0</itemsPerPage>\n"
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?count=2",
      CATALOG_ENTRIES_PREAMBLE("?count=2")
      "  <title>Filtered Entries (count=2)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>3</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>2</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?start=1&count=1",
      CATALOG_ENTRIES_PREAMBLE("?start=1&amp;count=1")
      "  <title>Filtered Entries (start=1&amp;count=1)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>3</totalResults>\n"
      "  <startIndex>1</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  const std::vector<std::string> queries = {
    "entries?start=-1&count=1",
    "entries?start=" + std::to_string(std::numeric_limits<size_t>::max()) + "&count=10"
  };
  for (const auto& query : queries) {
    const auto r = getFromCatalogEndpoint(query);
    ASSERT_NE(r, nullptr) << "query: " << query;
    EXPECT_EQ(r->status, 200) << "query: " << query;
    EXPECT_TRUE(kiwix::contains(r->body, "<totalResults>3</totalResults>"));
    EXPECT_TRUE(kiwix::contains(r->body, "<itemsPerPage>0</itemsPerPage>"));
    EXPECT_FALSE(kiwix::contains(r->body, "<entry>"));
  }
}

TEST_P(LibraryServerTest, catalog_entries_filtered_by_words)
{
  TEST_CATALOG_ENDPOINT("entries?q=ray%20charles",
    CATALOG_ENTRIES_PREAMBLE("?q=ray%20charles")
    "  <title>Filtered Entries (q=ray%20charles)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>3</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>3</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    EO(RAY_CHARLES_OPDS_ENTRY)
    EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
}

TEST_P(LibraryServerTest, catalog_entries_filtering_via_prefix_search)
{
  {
    TEST_CATALOG_ENDPOINT("entries?q=description:ray%20description:charles",
      CATALOG_ENTRIES_PREAMBLE("?q=description%3Aray%20description%3Acharles")
      "  <title>Filtered Entries (q=description%3Aray%20description%3Acharles)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>2</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>2</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }
  {
    TEST_CATALOG_ENDPOINT("entries?q=title:\"ray%20charles\"",
      CATALOG_ENTRIES_PREAMBLE("?q=title%3A%22ray%20charles%22")
      "  <title>Filtered Entries (q=title%3A%22ray%20charles%22)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }
}

TEST_P(LibraryServerTest, catalog_entries_filtering_with_word_exclusion)
{
  TEST_CATALOG_ENDPOINT("entries?q=ray%20-uncategorized",
    CATALOG_ENTRIES_PREAMBLE("?q=ray%20-uncategorized")
    "  <title>Filtered Entries (q=ray%20-uncategorized)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>2</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>2</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    EO(RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
}

TEST_P(LibraryServerTest, catalog_entries_filtering_special_queries)
{
  {
  // 'or' doesn't act as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=Or",
    CATALOG_ENTRIES_PREAMBLE("?q=Or")
    "  <title>Filtered Entries (q=Or)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'and' doesn't act as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=and",
    CATALOG_ENTRIES_PREAMBLE("?q=and")
    "  <title>Filtered Entries (q=and)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'not' doesn't act as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=not",
    CATALOG_ENTRIES_PREAMBLE("?q=not")
    "  <title>Filtered Entries (q=not)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'xor' doesn't act as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=xor",
    CATALOG_ENTRIES_PREAMBLE("?q=xor")
    "  <title>Filtered Entries (q=xor)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'or' acts as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=wikipedia%20or%20library",
    CATALOG_ENTRIES_PREAMBLE("?q=wikipedia%20or%20library")
    "  <title>Filtered Entries (q=wikipedia%20or%20library)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'and' acts as a Xapian boolean operator
  TEST_CATALOG_ENDPOINT("entries?q=wikipedia%20and%20articles",
    CATALOG_ENTRIES_PREAMBLE("?q=wikipedia%20and%20articles")
    "  <title>Filtered Entries (q=wikipedia%20and%20articles)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'near' doesn't act as a Xapian query operator
  TEST_CATALOG_ENDPOINT("entries?q=near",
    CATALOG_ENTRIES_PREAMBLE("?q=near")
    "  <title>Filtered Entries (q=near)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'adj' doesn't act as a Xapian query operator
  TEST_CATALOG_ENDPOINT("entries?q=adj",
    CATALOG_ENTRIES_PREAMBLE("?q=adj")
    "  <title>Filtered Entries (q=adj)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
    "</feed>\n"
  );
  }

  {
  // 'near' doesn't act as a Xapian query operator
  TEST_CATALOG_ENDPOINT("entries?q=charles%20near%20why",
    CATALOG_ENTRIES_PREAMBLE("?q=charles%20near%20why")
    "  <title>Filtered Entries (q=charles%20near%20why)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>0</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>0</itemsPerPage>\n"
    "</feed>\n"
  );
  }

  {
  // 'adj' doesn't act as a Xapian query operator
  TEST_CATALOG_ENDPOINT("entries?q=charles%20adj%20why",
    CATALOG_ENTRIES_PREAMBLE("?q=charles%20adj%20why")
    "  <title>Filtered Entries (q=charles%20adj%20why)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>0</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>0</itemsPerPage>\n"
    "</feed>\n"
  );
  }
}

// Only single book results here: the order of the books differs between
// /catalog/v2 and /catalog/v3 (see catalog_v2_entries_keep_their_order and
// catalog_v3_entries_order_is_not_affected_by_filters)
TEST_P(LibraryServerTest, catalog_entries_filtered_by_language)
{
  {
    TEST_CATALOG_ENDPOINT("entries?lang=rus",
      CATALOG_ENTRIES_PREAMBLE("?lang=rus")
      "  <title>Filtered Entries (lang=rus)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?lang=fra",
      CATALOG_ENTRIES_PREAMBLE("?lang=fra")
      "  <title>Filtered Entries (lang=fra)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      "</feed>\n"
    );
  }
}

TEST_P(LibraryServerTest, catalog_entries_filtered_by_category)
{
  {
    TEST_CATALOG_ENDPOINT("entries?category=jazz",
      CATALOG_ENTRIES_PREAMBLE("?category=jazz")
      "  <title>Filtered Entries (category=jazz)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?category=jazz,wikipedia",
      CATALOG_ENTRIES_PREAMBLE("?category=jazz%2Cwikipedia")
      "  <title>Filtered Entries (category=jazz%2Cwikipedia)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>2</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>2</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }
}

TEST_P(LibraryServerTest, catalog_entries_multiple_filters)
{
  {
    TEST_CATALOG_ENDPOINT("entries?lang=fra&category=jazz",
      CATALOG_ENTRIES_PREAMBLE("?lang=fra&amp;category=jazz")
      "  <title>Filtered Entries (lang=fra&amp;category=jazz)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      "</feed>\n"
    );
  }
}

TEST_P(LibraryServerTest, catalog_entries_filtered_by_flavour)
{
  {
    TEST_CATALOG_ENDPOINT("entries?flavour=maxi",
      CATALOG_ENTRIES_PREAMBLE("?flavour=maxi")
      "  <title>Filtered Entries (flavour=maxi)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?flavour=nopic",
      CATALOG_ENTRIES_PREAMBLE("?flavour=nopic")
      "  <title>Filtered Entries (flavour=nopic)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(CHARLES_RAY_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?flavour=",
      CATALOG_ENTRIES_PREAMBLE("?flavour=")
      "  <title>Filtered Entries (flavour=)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>1</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>1</itemsPerPage>\n"
      EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
      "</feed>\n"
    );
  }

  {
    TEST_CATALOG_ENDPOINT("entries?flavour=mini",
      CATALOG_ENTRIES_PREAMBLE("?flavour=mini")
      "  <title>Filtered Entries (flavour=mini)</title>\n"
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
      "  <totalResults>0</totalResults>\n"
      "  <startIndex>0</startIndex>\n"
      "  <itemsPerPage>0</itemsPerPage>\n"
      "</feed>\n"
    );
  }
}

// Title IDs are exposed only by /catalog/v3, hence the test below is not
// parameterized by the catalog endpoint version.

TEST_F(LibraryServerTest, catalog_v3_entries_filtered_by_title_id)
{
  const auto r = zfs1_->GET("/ROOT%23%3F/catalog/v3/entries?titleid=e0c5b2f4-1d8a-4b6e-9f3c-7a2d5e8b1c90");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(maskVariableOPDSFeedData(r->body),
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<feed xmlns=\"http://www.w3.org/2005/Atom\"\n"
    "      xmlns:dc=\"http://purl.org/dc/terms/\"\n"
    "      xmlns:kiwix=\"https://kiwix.org/namespace/opds\"\n"
    "      xmlns:opds=\"https://specs.opds.io/opds-1.2\"\n"
    "      xmlns:opensearch=\"http://a9.com/-/spec/opensearch/1.1/\">\n"
    "  <id>12345678-90ab-cdef-1234-567890abcdef</id>\n"
    "\n"
    "  <link rel=\"self\"\n"
    "        href=\"/ROOT%23%3F/catalog/v3/entries?titleid=e0c5b2f4-1d8a-4b6e-9f3c-7a2d5e8b1c90\"\n"
    "        type=\"application/atom+xml;profile=opds-catalog;kind=acquisition\"/>\n"
    "  <link rel=\"start\"\n"
    "        href=\"/ROOT%23%3F/catalog/v3/root.xml\"\n"
    "        type=\"application/atom+xml;profile=opds-catalog;kind=navigation\"/>\n"
    "  <link rel=\"up\"\n"
    "        href=\"/ROOT%23%3F/catalog/v3/root.xml\"\n"
    "        type=\"application/atom+xml;profile=opds-catalog;kind=navigation\"/>\n"
    "\n"
    "  <title>Filtered Entries (titleid=e0c5b2f4-1d8a-4b6e-9f3c-7a2d5e8b1c90)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    + ExpectedOutputRegistry::get("v3/RAY_CHARLES_OPDS_ENTRY") +
    "</feed>\n"
  );
}

// Only /catalog/v3 sorts its results (/catalog/v2 keeps its order), hence
// the tests below are not parameterized by the catalog endpoint version.

namespace
{

typedef std::vector<std::string> BookIds;

// Returns the IDs of the books in the OPDS feed at the given URL, in the
// order of the feed
BookIds getCatalogBookIds(ZimFileServer& server, const std::string& url)
{
  const auto r = server.GET(url.c_str());
  EXPECT_EQ(r->status, 200) << url;
  BookIds bookIds;
  const std::regex entryIdRegex("<entry>\\s*<id>urn:uuid:([^<]*)</id>");
  for ( std::sregex_iterator it(r->body.begin(), r->body.end(), entryIdRegex), end;
        it != end;
        ++it ) {
    bookIds.push_back((*it)[1]);
  }
  return bookIds;
}

} // unnamed namespace

TEST_F(LibraryServerTest, catalog_v3_entries_are_sorted_by_decreasing_popularity)
{
  ZimFileServer server(8003, ZimFileServer::CATALOG_ONLY_MODE, "./test/lib_for_popularity_sort_test.opds");

  // book_b has no popularity, hence is considered as popular as book_d (50).
  // Equally popular books of the same date are in the order of the library.
  EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v3/entries"),
            BookIds({"book_c", "book_b", "book_d", "book_a", "book_e"}));
  EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v3/partial_entries"),
            BookIds({"book_c", "book_b", "book_d", "book_a", "book_e"}));

  // All books match this query by their title, so they are in the same tier
  EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v3/entries?q=book"),
            BookIds({"book_c", "book_b", "book_d", "book_a", "book_e"}));

  // Pagination applies to the sorted results
  EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v3/entries?start=1&count=3"),
            BookIds({"book_b", "book_d", "book_a"}));
}

TEST_F(LibraryServerTest, catalog_v3_entries_title_matches_come_first)
{
  // The phrase is in the title of "Ray Charles", but only in the description
  // of "Charles, Ray" (which is more popular, but is in the 2nd tier)
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v3/entries?q=\"ray%20charles\""),
            BookIds({"raycharles", "charlesray"}));

  // Pagination applies to the whole sorted list, tiers included
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v3/entries?q=\"ray%20charles\"&start=1&count=1"),
            BookIds({"charlesray"}));

  // Both books match by their tags, hence are in the same tier. They are
  // equally popular and have the same date, so they are in the library order.
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v3/entries?q=public_tag"),
            BookIds({"raycharles", "raycharles_uncategorized"}));
}

TEST_F(LibraryServerTest, catalog_v3_entries_order_is_not_affected_by_filters)
{
  // The most popular books come first (charlesray has an unknown popularity,
  // considered as 50, while both Ray Charles books have a popularity of 46).
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v3/entries?lang=eng"),
            BookIds({"raycharles", "raycharles_uncategorized"}));
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v3/entries?lang=eng,fra"),
            BookIds({"charlesray", "raycharles", "raycharles_uncategorized"}));
}

TEST_F(LibraryServerTest, catalog_v2_entries_keep_their_order)
{
  {
    ZimFileServer server(8003, ZimFileServer::CATALOG_ONLY_MODE, "./test/lib_for_popularity_sort_test.opds");
    EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v2/entries"),
              BookIds({"book_a", "book_b", "book_c", "book_d", "book_e"}));
    EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v2/partial_entries"),
              BookIds({"book_a", "book_b", "book_c", "book_d", "book_e"}));
    EXPECT_EQ(getCatalogBookIds(server, "/ROOT%23%3F/catalog/v2/entries?start=1&count=3"),
              BookIds({"book_b", "book_c", "book_d"}));
  }

  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v2/entries?q=\"ray%20charles\""),
            BookIds({"charlesray", "raycharles"}));
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v2/entries?q=public_tag"),
            BookIds({"raycharles_uncategorized", "raycharles"}));

  // The language criterion also contributes to the relevance, which depends
  // on the length of the book title and description
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v2/entries?lang=eng"),
            BookIds({"raycharles_uncategorized", "raycharles"}));
  EXPECT_EQ(getCatalogBookIds(*zfs1_, "/ROOT%23%3F/catalog/v2/entries?lang=eng,fra"),
            BookIds({"charlesray", "raycharles_uncategorized", "raycharles"}));
}

TEST_P(LibraryServerTest, catalog_individual_entry_access)
{
  TEST_CATALOG_ENDPOINT("entry/raycharles",
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    EO(RAY_CHARLES_OPDS_ENTRY)
  );

  const auto r1 = getFromCatalogEndpoint("entry/non-existent-entry");
  EXPECT_EQ(r1->status, 404);
}

TEST_P(LibraryServerTest, catalog_partial_entries)
{
  TEST_CATALOG_ENDPOINT("partial_entries", EO(CATALOG_PARTIAL_ENTRIES));
}

TEST_P(LibraryServerTest, ThumbnailMimeTypeHandling)
{
  // XXX: The checks performed in this unit-test are implicitly present
  // XXX: in the catalog_entries_catalog_only_mode unit-test.
  resetServer(ZimFileServer::CATALOG_ONLY_MODE);
  const auto r = getFromCatalogEndpoint("entries");
  EXPECT_EQ(r->status, 200);

  EXPECT_TRUE(kiwix::contains(r->body,
    "<link rel=\"http://opds-spec.org/image/thumbnail\"\n"
    "          href=\"/ROOT%23%3F/catalog/" + catalogEndpointVersion() + "/illustration/raycharles/?size=48\"\n"
    "          type=\"image/png;width=48;height=48;scale=1\"/>"
  ));

  EXPECT_FALSE(kiwix::contains(r->body, "illustration/charlesray/"));
  EXPECT_FALSE(kiwix::contains(r->body, "illustration/inaccessiblezim/"));
}

#define EXPECT_FILTERING_RESULTS(SEARCH_TERM, RESULT_COUNT, OPDS_ENTRIES)      \
  {                                                                         \
    TEST_CATALOG_ENDPOINT("entries?q=" SEARCH_TERM,                         \
      CATALOG_ENTRIES_PREAMBLE("?q=" SEARCH_TERM)                        \
      "  <title>Filtered Entries (q=" SEARCH_TERM ")</title>\n"             \
      "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"                         \
      "  <totalResults>" #RESULT_COUNT "</totalResults>\n"                  \
      "  <startIndex>0</startIndex>\n"                                      \
      "  <itemsPerPage>" #RESULT_COUNT "</itemsPerPage>\n"                  \
                                                                            \
      OPDS_ENTRIES                                                          \
                                                                            \
      "</feed>\n"                                                           \
    );                                                                      \
  }

TEST_P(LibraryServerTest, catalog_entries_filtering_includes_public_tags)
{
  EXPECT_FILTERING_RESULTS("public_tag_without_a_value",
                        1,
                        EO(RAY_CHARLES_OPDS_ENTRY)
  );

  EXPECT_FILTERING_RESULTS("public_tag_with_a_value",
                        1,
                        EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
  );

  // prefix search works on tag names (see also
  // catalog_v2_entries_keep_their_order and
  // catalog_v3_entries_title_matches_come_first)
  EXPECT_FILTERING_RESULTS("value_of_a_public_tag",
                        1,
                        EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
  );

  // prefix search works on tag values
  EXPECT_FILTERING_RESULTS("value_of",
                        1,
                        EO(UNCATEGORIZED_RAY_CHARLES_OPDS_ENTRY)
  );
}

#define EXPECT_ZERO_RESULTS(SEARCH_TERM) EXPECT_FILTERING_RESULTS(SEARCH_TERM, 0, )

TEST_P(LibraryServerTest, catalog_entries_filtering_on_tags_is_not_an_any_substring_match)
{
  EXPECT_ZERO_RESULTS("tag_with")
  EXPECT_ZERO_RESULTS("alue_of_a_public_tag")
}

TEST_P(LibraryServerTest, catalog_entries_filtering_excludes_hidden_tags)
{
  EXPECT_ZERO_RESULTS("_private_tag_without_a_value");
  EXPECT_ZERO_RESULTS("private_tag_without_a_value");
  EXPECT_ZERO_RESULTS("value_of_a_private_tag");

#undef EXPECT_ZERO_RESULTS
}

TEST_P(LibraryServerTest, no_name_mapper_returned_catalog_use_uuid_in_link)
{
  resetServer(ZimFileServer::NO_NAME_MAPPER);
  const auto r = getFromCatalogEndpoint("entries?tag=_category:jazz");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(maskVariableOPDSFeedData(r->body),
    CATALOG_ENTRIES_PREAMBLE("?tag=_category%3Ajazz")
    "  <title>Filtered Entries (tag=_category%3Ajazz)</title>\n"
    "  <updated>YYYY-MM-DDThh:mm:ssZ</updated>\n"
    "  <totalResults>1</totalResults>\n"
    "  <startIndex>0</startIndex>\n"
    "  <itemsPerPage>1</itemsPerPage>\n"
    EO(CHARLES_RAY_OPDS_ENTRY_NO_NAMEMAPPER)
    "</feed>\n"
  );
}


TEST_P(LibraryServerTest, no_name_mapper_catalog_individual_entry_access)
{
  resetServer(ZimFileServer::NO_NAME_MAPPER);
  const auto r = getFromCatalogEndpoint("entry/raycharles");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(maskVariableOPDSFeedData(r->body),
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    EO(RAY_CHARLES_OPDS_ENTRY_NO_NAMEMAPPER)
  );

  const auto r1 = getFromCatalogEndpoint("entry/non-existent-entry");
  EXPECT_EQ(r1->status, 404);
}

TEST_F(LibraryServerTest, noJS) {
  // no_js_default
  auto r = zfs1_->GET("/ROOT%23%3F/nojs");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->body,
            HTML_PREAMBLE
            FILTERS_HTML("")
            HOME_BODY_TEXT("3")
            CHARLES_RAY_BOOK_HTML
            RAY_CHARLES_BOOK_HTML
            RAY_CHARLES_UNCTZ_BOOK_HTML
            FINAL_HTML_TEXT);

  // no_js_eng_lang
  r = zfs1_->GET("/ROOT%23%3F/nojs?lang=eng");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->body,
            HTML_PREAMBLE
            FILTERS_HTML(" selected ")
            HOME_BODY_TEXT("2")
            RAY_CHARLES_BOOK_HTML
            RAY_CHARLES_UNCTZ_BOOK_HTML
            FINAL_HTML_TEXT);

  // no_js_no_books
  r = zfs1_->GET("/ROOT%23%3F/nojs?lang=fas");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->body,
            HTML_PREAMBLE
            FILTERS_HTML("")
            HOME_BODY_0_RESULTS
            FINAL_HTML_TEXT);

  // no_js_download (multiple links generated from a single direct link)
  r = zfs1_->GET("/ROOT%23%3F/nojs/download/zimfile_raycharles_uncategorized");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->body, RAY_CHARLES_UNCTZ_DOWNLOAD);

  // no_js_download (multiple links as specified in library.opds)
  r = zfs1_->GET("/ROOT%23%3F/nojs/download/zimfile_raycharles");
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->body, RAY_CHARLES_DOWNLOAD);
}

TEST(NoJSLibraryPage, booksAreSortedByDecreasingPopularity) {
  ZimFileServer server(8003, ZimFileServer::CATALOG_ONLY_MODE, "./test/lib_for_popularity_sort_test.opds");

  const auto getBookTitles = [&server](const std::string& url) {
    const auto r = server.GET(url.c_str());
    EXPECT_EQ(r->status, 200);
    std::vector<std::string> bookTitles;
    const std::regex bookTitleRegex("<div id=\"book__title\">([^<]*)</div>");
    for ( std::sregex_iterator it(r->body.begin(), r->body.end(), bookTitleRegex), end;
          it != end;
          ++it ) {
      bookTitles.push_back((*it)[1]);
    }
    return bookTitles;
  };

  // Book B has no popularity, hence is considered as popular as Book D (50).
  // Equally popular books of the same date are in the order of the library.
  const std::vector<std::string> expectedTitles{
    "Book C", "Book B", "Book D", "Book A", "Book E"
  };
  EXPECT_EQ(getBookTitles("/ROOT%23%3F/nojs"), expectedTitles);
  // All books match this query by their title, so they are in the same tier
  EXPECT_EQ(getBookTitles("/ROOT%23%3F/nojs?q=book"), expectedTitles);
}

TEST(NoJSDownloadLinks, eachAcquisitionLinkIsUsedAsIs) {
  ZimFileServer server(8003, ZimFileServer::DEFAULT_OPTIONS, "./test/nojs_download_links.opds");

  auto r = server.GET("/ROOT%23%3F/nojs/download/zimfile_raycharles_uncategorized");
  EXPECT_EQ(r->status, 200);
  const char expected_output[] = R"(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta http-equiv="X-UA-Compatible" content="IE=edge">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Download book</title>
</head>
<style>
    .downloadLinksTitle {
        text-align: center;
        font-size: 32px;
        margin-bottom: 8px;
    }
</style>
<body>
    <div class="downloadLinksTitle">
        Download links for <b><i>All links</i></b>
    </div>
    <a href="https://example.com/all.zim" download>
        <div>Direct</div>
    </a>
    <a href="https://example.com/all.zim.meta4" download>
        <div>Metalink</div>
    </a>
    <a href="https://example.com/all.zim.sha256" download>
        <div>SHA-256 checksum</div>
    </a>
    <a href="magnet:?xt=urn:btih:allzim" target="_blank">
        <div>Magnet link</div>
    </a>
    <a href="https://example.com/all.zim.tor" download>
        <div>BitTorrent</div>
    </a>
</body>
</html>)";
  EXPECT_EQ(r->body, expected_output);
}

TEST(NoJSDownloadLinks, missingLinkKindsAreOmitted) {
  ZimFileServer server(8003, ZimFileServer::DEFAULT_OPTIONS, "./test/nojs_download_links.opds");

  auto r = server.GET("/ROOT%23%3F/nojs/download/zimfile_raycharles");
  EXPECT_EQ(r->status, 200);
  const char expected_output[] = R"(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta http-equiv="X-UA-Compatible" content="IE=edge">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Download book</title>
</head>
<style>
    .downloadLinksTitle {
        text-align: center;
        font-size: 32px;
        margin-bottom: 8px;
    }
</style>
<body>
    <div class="downloadLinksTitle">
        Download links for <b><i>Metalink only</i></b>
    </div>
    <a href="https://example.com/only.zim.meta4" download>
        <div>Metalink</div>
    </a>
</body>
</html>)";
  EXPECT_EQ(r->body, expected_output);
}

TEST_F(LibraryServerTest, noJS_catalogOnlyMode) {
  const std::string contentServerUrl = "https://demo.kiwix.org";
  const auto fixContentLinks = [=](std::string s) -> std::string {
    s = replace(s, "/ROOT%23%3F/content", contentServerUrl + "/content");
    return s;
  };

  resetServer(ZimFileServer::CATALOG_ONLY_MODE, contentServerUrl);

  auto r = zfs1_->GET("/ROOT%23%3F/nojs");
  EXPECT_EQ(r->status, 200);

  const std::string expectedHTML =
            HTML_PREAMBLE
            FILTERS_HTML("")
            HOME_BODY_TEXT("4")
            + fixContentLinks(CHARLES_RAY_BOOK_HTML)
            + fixContentLinks(INACCESSIBLEZIMFILE_BOOK_HTML)
            + fixContentLinks(RAY_CHARLES_BOOK_HTML)
            + fixContentLinks(RAY_CHARLES_UNCTZ_BOOK_HTML)
            + FINAL_HTML_TEXT;

  EXPECT_EQ(r->body, expectedHTML);

  { // test with empty rootLocation
    const auto fixRoot = [=](std::string s) -> std::string {
      s = replace(s, "/ROOT%23%3F/", "/");
      return s;
    };

    ZimFileServer::Cfg serverCfg;
    serverCfg.root = "";
    serverCfg.options = ZimFileServer::CATALOG_ONLY_MODE;
    serverCfg.contentServerUrl = contentServerUrl;

    resetServer(serverCfg);

    auto r = zfs1_->GET("/nojs");
    EXPECT_EQ(r->status, 200);
    EXPECT_EQ(r->body, fixRoot(expectedHTML));
  }
}

#undef EXPECT_FILTERING_RESULTS


TEST_P(LibraryServerTest, invalid_optional_parameters)
{
  const auto valid = getFromCatalogEndpoint("entries?count=1");
  ASSERT_NE(valid, nullptr);
  ASSERT_EQ(valid->status, 200);

  const std::vector<std::string> queries = {
    "entries?start=eleven",
    "entries?count=invalid&count=1",
    "entries?count=1%2E5",
    "entries?count=0.1",
    "entries?start=10px",
    "entries?count=99999999999999999999999999",
    "entries?count=%20",
    "entries?maxsize=12MB",
    "partial_entries?count=abc"
  };

  for (const auto& query : queries) {
    SCOPED_TRACE(query);
    const auto r = getFromCatalogEndpoint(query);
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(r->status, 400);
  }
}


TEST_P(LibraryServerTest, optional_parameter_compatibility)
{
  const auto r = getFromCatalogEndpoint(
      "entries?count=abc&format=xml&userlang=test");
  ASSERT_NE(r, nullptr);
  EXPECT_EQ(r->status, 400);
  EXPECT_NE(r->body.find(
      "<detail>Invalid value for query parameter count.</detail>"),
      std::string::npos);
}


TEST_P(LibraryServerTest, optional_parameter_result_counts)
{
  std::vector<std::pair<std::string, size_t>> cases = {
    {"entries", 3},
    {"entries?count=&start=", 3},
    {"entries?maxsize=", 3},
    {"entries?maxsize=0", 0},
    {"entries?count=%31", 1},
    {"entries?count=0", 0},
    {"entries?count=1", 1},
    {"entries?count=-1", 3},
    {"entries?start=1&count=1", 1},
    {"entries?start=-1&count=1", 0},
    {"entries?count=1&count=invalid", 1}
  };

  if (sizeof(size_t) > 4) {
    cases.emplace_back("entries?maxsize=4294967296", 3);
  }

  for (const auto& item : cases) {
    SCOPED_TRACE(item.first);

    const auto r = getFromCatalogEndpoint(item.first);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->status, 200);

    size_t entries = 0;
    size_t position = 0;

    while ((position = r->body.find(
        "<entry>", position)) != std::string::npos) {
      ++entries;
      position += 7;
    }

    EXPECT_EQ(entries, item.second);
  }
}
