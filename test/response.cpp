#include "../src/server/response.h"
#include "gtest/gtest.h"

#include "../src/server/request_context.h"

#include <algorithm>
#include <regex>

namespace
{

using namespace kiwix;

RequestContext makeHttpGetRequest(const std::string& url,
                                  const RequestContext::NameValuePairs& headers,
                                  const RequestContext::NameValuePairs& queryArgs)
{
  return RequestContext(url, 0, "GET", "1.1", headers, queryArgs);
}

std::string getResponseContent(const ContentResponseBlueprint& crb)
{
  return crb.generateResponseObject()->getContent();
}

// Cache ids of static resources depend on the line endings of the build
// platform (they differ on Windows), so they are not compared.
std::string removeCacheIds(const std::string& s)
{
  return std::regex_replace(s, std::regex("cacheid=[0-9a-f]+"), "cacheid=");
}

} // unnamed namespace



TEST(HTTPErrorResponse, shouldBeInEnglishByDefault) {
  const RequestContext req = makeHttpGetRequest("/asdf", {}, {});
  HTTPErrorResponse errResp(req, MHD_HTTP_NOT_FOUND,
                            "404-page-title",
                            "404-page-heading",
                            "/css/error.css",
                            /*includeKiwixResponseData=*/true);

  errResp += ParameterizedMessage("suggest-search",
                              {
                                { "PATTERN",    "asdf"   },
                                { "SEARCH_URL", "/search?q=asdf" }
             });

  EXPECT_EQ(removeCacheIds(getResponseContent(errResp)),
removeCacheIds(R"(<!DOCTYPE html>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head>
    <meta content="text/html;charset=UTF-8" http-equiv="content-type" />
    <title>Content not found</title>
    <link type="text/css" href="/css/error.css" rel="Stylesheet" />
    <script type="module" src="/skin/i18n.js?cacheid=eca0b41c"></script>
    <script type="text/javascript" src="/skin/languages.js?cacheid=96e6ab18" defer></script>
    <script>
      window.KIWIX_RESPONSE_TEMPLATE = "&lt;!DOCTYPE html&gt;\n&lt;html xmlns=&quot;http://www.w3.org/1999/xhtml&quot;&gt;\n  &lt;head&gt;\n    &lt;meta content=&quot;text/html;charset=UTF-8&quot; http-equiv=&quot;content-type&quot; /&gt;\n    &lt;title&gt;{{PAGE_TITLE}}&lt;/title&gt;\n{{#CSS_URL}}\n    &lt;link type=&quot;text/css&quot; href=&quot;{{{CSS_URL}}}&quot; rel=&quot;Stylesheet&quot; /&gt;\n{{/CSS_URL}}{{#KIWIX_RESPONSE_DATA}}    &lt;script type=&quot;module&quot; src=&quot;{{root}}/skin/i18n.js?cacheid=eca0b41c&quot;&gt;&lt;/script&gt;\n    &lt;script type=&quot;text/javascript&quot; src=&quot;{{root}}/skin/languages.js?cacheid=96e6ab18&quot; defer&gt;&lt;/script&gt;\n    &lt;script&gt;\n      window.KIWIX_RESPONSE_TEMPLATE = &quot;{{KIWIX_RESPONSE_TEMPLATE}}&quot;;\n      window.KIWIX_RESPONSE_DATA = {{{KIWIX_RESPONSE_DATA}}};\n    &lt;/script&gt;{{/KIWIX_RESPONSE_DATA}}\n  &lt;/head&gt;\n  &lt;body&gt;\n    &lt;h1&gt;{{PAGE_HEADING}}&lt;/h1&gt;\n{{#details}}\n    &lt;p&gt;\n      {{{p}}}\n    &lt;/p&gt;\n{{/details}}\n{{#languageSuggestions}}\n    &lt;p&gt;\n      {{{heading}}}\n    &lt;/p&gt;\n    &lt;ul&gt;\n{{#links}}\n      &lt;li&gt;&lt;a href=&quot;{{href}}&quot;&gt;{{label}} ({{count}})&lt;/a&gt;&lt;/li&gt;\n{{/links}}\n    &lt;/ul&gt;\n{{/languageSuggestions}}  &lt;/body&gt;\n&lt;/html&gt;\n";
      window.KIWIX_RESPONSE_DATA = { "CSS_URL" : "/css/error.css", "PAGE_HEADING" : { "msgid" : "404-page-heading", "params" : { } }, "PAGE_TITLE" : { "msgid" : "404-page-title", "params" : { } }, "details" : [ { "p" : { "msgid" : "suggest-search", "params" : { "PATTERN" : "asdf", "SEARCH_URL" : "/search?q=asdf" } } } ], "root" : "" };
    </script>
  </head>
  <body>
    <h1>Not Found</h1>
    <p>
      Make a full text search for <a href="/search?q=asdf">asdf</a>
    </p>
  </body>
</html>
)"));
}

TEST(HTTPErrorResponse, shouldBeTranslatable) {
  const RequestContext req = makeHttpGetRequest("/asdf",
                              /* headers */     {},
                              /* query args */  {{"userlang", "test"}}
  );

  HTTPErrorResponse errResp(req, MHD_HTTP_NOT_FOUND,
                            "404-page-title",
                            "404-page-heading",
                            "/css/error.css",
                            /*includeKiwixResponseData=*/true);

  errResp += ParameterizedMessage("suggest-search",
                              {
                                { "PATTERN",    "asdf"   },
                                { "SEARCH_URL", "/search?q=asdf" }
             });

  EXPECT_EQ(removeCacheIds(getResponseContent(errResp)),
removeCacheIds(R"(<!DOCTYPE html>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head>
    <meta content="text/html;charset=UTF-8" http-equiv="content-type" />
    <title>[I18N TESTING] Not Found - Try Again</title>
    <link type="text/css" href="/css/error.css" rel="Stylesheet" />
    <script type="module" src="/skin/i18n.js?cacheid=eca0b41c"></script>
    <script type="text/javascript" src="/skin/languages.js?cacheid=96e6ab18" defer></script>
    <script>
      window.KIWIX_RESPONSE_TEMPLATE = "&lt;!DOCTYPE html&gt;\n&lt;html xmlns=&quot;http://www.w3.org/1999/xhtml&quot;&gt;\n  &lt;head&gt;\n    &lt;meta content=&quot;text/html;charset=UTF-8&quot; http-equiv=&quot;content-type&quot; /&gt;\n    &lt;title&gt;{{PAGE_TITLE}}&lt;/title&gt;\n{{#CSS_URL}}\n    &lt;link type=&quot;text/css&quot; href=&quot;{{{CSS_URL}}}&quot; rel=&quot;Stylesheet&quot; /&gt;\n{{/CSS_URL}}{{#KIWIX_RESPONSE_DATA}}    &lt;script type=&quot;module&quot; src=&quot;{{root}}/skin/i18n.js?cacheid=eca0b41c&quot;&gt;&lt;/script&gt;\n    &lt;script type=&quot;text/javascript&quot; src=&quot;{{root}}/skin/languages.js?cacheid=96e6ab18&quot; defer&gt;&lt;/script&gt;\n    &lt;script&gt;\n      window.KIWIX_RESPONSE_TEMPLATE = &quot;{{KIWIX_RESPONSE_TEMPLATE}}&quot;;\n      window.KIWIX_RESPONSE_DATA = {{{KIWIX_RESPONSE_DATA}}};\n    &lt;/script&gt;{{/KIWIX_RESPONSE_DATA}}\n  &lt;/head&gt;\n  &lt;body&gt;\n    &lt;h1&gt;{{PAGE_HEADING}}&lt;/h1&gt;\n{{#details}}\n    &lt;p&gt;\n      {{{p}}}\n    &lt;/p&gt;\n{{/details}}\n{{#languageSuggestions}}\n    &lt;p&gt;\n      {{{heading}}}\n    &lt;/p&gt;\n    &lt;ul&gt;\n{{#links}}\n      &lt;li&gt;&lt;a href=&quot;{{href}}&quot;&gt;{{label}} ({{count}})&lt;/a&gt;&lt;/li&gt;\n{{/links}}\n    &lt;/ul&gt;\n{{/languageSuggestions}}  &lt;/body&gt;\n&lt;/html&gt;\n";
      window.KIWIX_RESPONSE_DATA = { "CSS_URL" : "/css/error.css", "PAGE_HEADING" : { "msgid" : "404-page-heading", "params" : { } }, "PAGE_TITLE" : { "msgid" : "404-page-title", "params" : { } }, "details" : [ { "p" : { "msgid" : "suggest-search", "params" : { "PATTERN" : "asdf", "SEARCH_URL" : "/search?q=asdf" } } } ], "root" : "" };
    </script>
  </head>
  <body>
    <h1>[I18N TESTING] Content not found, but at least the server is alive</h1>
    <p>
      [I18N TESTING] Make a full text search for <a href="/search?q=asdf">asdf</a>
    </p>
  </body>
</html>
)"));
}

TEST(HTTPErrorResponse, shouldNotAllowBreakingOutOfTheScriptTag) {
  const RequestContext req = makeHttpGetRequest("/asdf", {}, {});
  HTTPErrorResponse errResp(req, MHD_HTTP_NOT_FOUND,
                            "404-page-title",
                            "404-page-heading",
                            "/css/error.css",
                            /*includeKiwixResponseData=*/true);

  errResp += ParameterizedMessage("suggest-search",
                              {
                                { "PATTERN",    "</SCRIPT><script>alert(1)</script>" },
                                { "SEARCH_URL", "/search?q=asdf" }
             });

  std::string content = getResponseContent(errResp);
  std::transform(content.begin(), content.end(), content.begin(), ::tolower);

  // The only "</script>" sequences in the page must be the ones closing the
  // i18n.js, languages.js and the inline script tags. The HTML parser
  // matches that sequence case-insensitively.
  size_t count = 0;
  for ( size_t pos = content.find("</script>"); pos != std::string::npos;
        pos = content.find("</script>", pos + 1) ) {
    ++count;
  }
  EXPECT_EQ(count, 3U) << content;
}

TEST(HTTPErrorResponse, shouldRenderLanguageSuggestions) {
  const RequestContext req = makeHttpGetRequest("/search", {}, {});
  HTTPErrorResponse errResp(req, MHD_HTTP_BAD_REQUEST,
                            "400-page-title",
                            "400-page-heading",
                            "",
                            /*includeKiwixResponseData=*/true);

  errResp += nonParameterizedMessage("confusion-of-tongues");
  errResp.setLanguageSuggestions({
    { "/search?pattern=a&books.filter.lang=tur", "tur", 4 },
    { "/search?pattern=a&books.filter.lang=eng", "eng", 3 }
  });

  EXPECT_EQ(removeCacheIds(getResponseContent(errResp)),
removeCacheIds(R"(<!DOCTYPE html>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head>
    <meta content="text/html;charset=UTF-8" http-equiv="content-type" />
    <title>Invalid request</title>
    <script type="module" src="/skin/i18n.js?cacheid=eca0b41c"></script>
    <script type="text/javascript" src="/skin/languages.js?cacheid=96e6ab18" defer></script>
    <script>
      window.KIWIX_RESPONSE_TEMPLATE = "&lt;!DOCTYPE html&gt;\n&lt;html xmlns=&quot;http://www.w3.org/1999/xhtml&quot;&gt;\n  &lt;head&gt;\n    &lt;meta content=&quot;text/html;charset=UTF-8&quot; http-equiv=&quot;content-type&quot; /&gt;\n    &lt;title&gt;{{PAGE_TITLE}}&lt;/title&gt;\n{{#CSS_URL}}\n    &lt;link type=&quot;text/css&quot; href=&quot;{{{CSS_URL}}}&quot; rel=&quot;Stylesheet&quot; /&gt;\n{{/CSS_URL}}{{#KIWIX_RESPONSE_DATA}}    &lt;script type=&quot;module&quot; src=&quot;{{root}}/skin/i18n.js?cacheid=eca0b41c&quot;&gt;&lt;/script&gt;\n    &lt;script type=&quot;text/javascript&quot; src=&quot;{{root}}/skin/languages.js?cacheid=96e6ab18&quot; defer&gt;&lt;/script&gt;\n    &lt;script&gt;\n      window.KIWIX_RESPONSE_TEMPLATE = &quot;{{KIWIX_RESPONSE_TEMPLATE}}&quot;;\n      window.KIWIX_RESPONSE_DATA = {{{KIWIX_RESPONSE_DATA}}};\n    &lt;/script&gt;{{/KIWIX_RESPONSE_DATA}}\n  &lt;/head&gt;\n  &lt;body&gt;\n    &lt;h1&gt;{{PAGE_HEADING}}&lt;/h1&gt;\n{{#details}}\n    &lt;p&gt;\n      {{{p}}}\n    &lt;/p&gt;\n{{/details}}\n{{#languageSuggestions}}\n    &lt;p&gt;\n      {{{heading}}}\n    &lt;/p&gt;\n    &lt;ul&gt;\n{{#links}}\n      &lt;li&gt;&lt;a href=&quot;{{href}}&quot;&gt;{{label}} ({{count}})&lt;/a&gt;&lt;/li&gt;\n{{/links}}\n    &lt;/ul&gt;\n{{/languageSuggestions}}  &lt;/body&gt;\n&lt;/html&gt;\n";
      window.KIWIX_RESPONSE_DATA = { "CSS_URL" : false, "PAGE_HEADING" : { "msgid" : "400-page-heading", "params" : { } }, "PAGE_TITLE" : { "msgid" : "400-page-title", "params" : { } }, "details" : [ { "p" : { "msgid" : "confusion-of-tongues", "params" : { } } } ], "languageSuggestions" : { "heading" : { "msgid" : "search-in-one-language", "params" : { } }, "links" : [ { "count" : "4", "href" : "/search?pattern=a&books.filter.lang=tur", "label" : "tur" }, { "count" : "3", "href" : "/search?pattern=a&books.filter.lang=eng", "label" : "eng" } ] }, "root" : "" };
    </script>
  </head>
  <body>
    <h1>Invalid request</h1>
    <p>
      Two or more books in different languages would participate in search, which may lead to confusing results.
    </p>
    <p>
      Search in one language:
    </p>
    <ul>
      <li><a href="/search?pattern=a&amp;books.filter.lang=tur">tur (4)</a></li>
      <li><a href="/search?pattern=a&amp;books.filter.lang=eng">eng (3)</a></li>
    </ul>
  </body>
</html>
)"));
}

TEST(ETag, defaultConstructed) {
  const ETag etag;
  EXPECT_FALSE(bool(etag));
  EXPECT_EQ(etag.get_etag(), "");
  EXPECT_FALSE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_FALSE(etag.get_option(ETag::COMPRESSED_CONTENT));
}

TEST(ETag, setBodyAndGetETag) {
  // Diverse body formats: UUID, single-char, pure numeric, and hyphenated/underscored IDs
  ETag etag;
  etag.set_body("6f1d19d0-633f-087b-fb55-7ac324ff9baf");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/")");

  etag.set_body("x");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("x/")");

  etag.set_body("1234567890");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("1234567890/")");

  etag.set_body("archive_2026-content");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("archive_2026-content/")");
}

TEST(ETag, optionsManagement) {
  ETag etag;
  etag.set_body("6f1d19d0-633f-087b-fb55-7ac324ff9baf");

  // Options are added and automatically kept sorted ("Zz")
  etag.set_option(ETag::COMPRESSED_CONTENT);
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));
  EXPECT_FALSE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_EQ(etag.get_etag(), R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/z")");

  etag.set_option(ETag::ZIM_CONTENT);
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));
  EXPECT_EQ(etag.get_etag(), R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/Zz")");

  // Duplicate option calls must not duplicate characters
  etag.set_option(ETag::ZIM_CONTENT);
  EXPECT_EQ(etag.get_etag(), R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/Zz")");
}

TEST(ETag, matchStrongETag) {
  // Without options (using pure numeric string)
  auto etag = ETag::match(R"("1234567890/")", "1234567890");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("1234567890/")");
  EXPECT_FALSE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_FALSE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // With single option (using UUID)
  etag = ETag::match(R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/Z")", "6f1d19d0-633f-087b-fb55-7ac324ff9baf");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf/Z")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_FALSE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // With multiple options (using hyphenated/underscored name)
  etag = ETag::match(R"("archive_2026-content/Zz")", "archive_2026-content");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("archive_2026-content/Zz")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // Non-matching body
  EXPECT_FALSE(bool(ETag::match(R"("other_body/Z")", "expected_body")));
}

TEST(ETag, matchWeakETag) {
  // Without options (using alphabetic string)
  auto etag = ETag::match(R"(W/"abcdefghijklmn/")", "abcdefghijklmn");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("abcdefghijklmn/")");

  // With option (using UUID)
  etag = ETag::match(R"(W/"7c9e6679-7425-40de-944b-e07fc1f90ae7/Z")", "7c9e6679-7425-40de-944b-e07fc1f90ae7");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("7c9e6679-7425-40de-944b-e07fc1f90ae7/Z")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));

  // With multiple options (using alphanumeric ID)
  etag = ETag::match(R"(W/"doc-entry-42/Zz")", "doc-entry-42");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("doc-entry-42/Zz")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // Non-matching body
  EXPECT_FALSE(bool(ETag::match(R"(W/"weak-tag-1/Z")", "weak-tag-2")));
}

TEST(ETag, matchInList) {
  // Matching at the beginning of the list
  auto etag = ETag::match(
      R"(W/"first-uuid-1111/Zz", "second-uuid-2222/Z", "third-uuid-3333/")",
      "first-uuid-1111");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("first-uuid-1111/Zz")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // Matching in the middle of the list
  etag = ETag::match(
      R"("first-uuid-1111/Z", W/"second-uuid-2222/Zz", "third-uuid-3333/")",
      "second-uuid-2222");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("second-uuid-2222/Zz")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // Matching at the end of the list
  etag = ETag::match(
      R"("first-uuid-1111/Z", "second-uuid-2222/", W/"third-uuid-3333/Zz")",
      "third-uuid-3333");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("third-uuid-3333/Zz")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));
  EXPECT_TRUE(etag.get_option(ETag::COMPRESSED_CONTENT));

  // Matching single-element list (both start and end)
  etag = ETag::match(R"("only-uuid-4444/Z")", "only-uuid-4444");
  EXPECT_TRUE(bool(etag));
  EXPECT_EQ(etag.get_etag(), R"("only-uuid-4444/Z")");
  EXPECT_TRUE(etag.get_option(ETag::ZIM_CONTENT));

  // No match in list
  EXPECT_FALSE(bool(ETag::match(
      R"("first-uuid-1111/Z", W/"second-uuid-2222/Zz", "third-uuid-3333/")",
      "non-existent-uuid")));
}

TEST(ETag, matchMalformedOrInvalid) {
  // Empty, whitespace, or bare prefixes
  EXPECT_FALSE(bool(ETag::match("", "target")));
  EXPECT_FALSE(bool(ETag::match("   ", "target")));
  EXPECT_FALSE(bool(ETag::match("W", "target")));
  EXPECT_FALSE(bool(ETag::match("W/", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(W/"")", "target")));

  // Prefixes other than W/ (case-sensitive check: lowercase "w/", other single letters, or multiple characters)
  EXPECT_FALSE(bool(ETag::match(R"(w/"target/")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(X/"target/")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(V/"target/")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(INVALID/"target/")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(W//"target/")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(/W/"target/")", "target")));

  // Commas and quotes
  EXPECT_FALSE(bool(ETag::match(",", "target")));
  EXPECT_FALSE(bool(ETag::match(R"(")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"("")", "target")));
  EXPECT_FALSE(bool(ETag::match(R"("""")", "target")));

  // Missing slash
  EXPECT_FALSE(bool(ETag::match(R"("6f1d19d0-633f-087b-fb55-7ac324ff9baf")", "6f1d19d0-633f-087b-fb55-7ac324ff9baf")));
  EXPECT_FALSE(bool(ETag::match(R"(W/"6f1d19d0-633f-087b-fb55-7ac324ff9baf")", "6f1d19d0-633f-087b-fb55-7ac324ff9baf")));

  // Extra slashes or empty body
  EXPECT_FALSE(bool(ETag::match(R"("nested/path/to/resource/Z")", "nested/path/to/resource")));
  EXPECT_FALSE(bool(ETag::match(R"("12345//")", "12345")));
  EXPECT_FALSE(bool(ETag::match(R"("/Z")", "")));

  // Invalid or unsorted option characters
  EXPECT_FALSE(bool(ETag::match(R"("custom-id/X")", "custom-id")));
  EXPECT_FALSE(bool(ETag::match(R"("custom-id/1")", "custom-id")));
  EXPECT_FALSE(bool(ETag::match(R"("custom-id/zZ")", "custom-id")));
  EXPECT_FALSE(bool(ETag::match(R"("custom-id/ZZ")", "custom-id")));
}

TEST(ItemChunk, wholeItem) {
  const auto c = getItemChunk(/*itemSize=*/20077, /*rangeStart=*/0, /*pos=*/0, /*maxChunkSize=*/16384);
  EXPECT_EQ(0U, c.offset);
  EXPECT_EQ(16384U, c.size);

  const auto c2 = getItemChunk(20077, 0, 16384, 16384);
  EXPECT_EQ(16384U, c2.offset);
  EXPECT_EQ(3693U, c2.size);
}

TEST(ItemChunk, partialContent) {
  const auto c = getItemChunk(20077, 123, 0, 16384);
  EXPECT_EQ(123U, c.offset);
  EXPECT_EQ(16384U, c.size);

  const auto c2 = getItemChunk(20077, 123, 16384, 16384);
  EXPECT_EQ(16507U, c2.offset);
  EXPECT_EQ(3570U, c2.size);
}

TEST(ItemChunk, endOfItem) {
  EXPECT_EQ(1U, getItemChunk(20077, 20000, 76, 16384).size);
  EXPECT_EQ(0U, getItemChunk(20077, 20000, 77, 16384).size);
}

TEST(ItemChunk, rangeStartingBeyond2GB) {
  // Range: bytes=2500000000-2500000015 of a 3GB item
  const auto c = getItemChunk(3000000000ULL, 2500000000ULL, 0, 16);
  EXPECT_EQ(2500000000ULL, c.offset);
  EXPECT_EQ(16U, c.size);

  const auto c2 = getItemChunk(3000000000ULL, 2500000000ULL, 499999990ULL, 16384);
  EXPECT_EQ(2999999990ULL, c2.offset);
  EXPECT_EQ(10U, c2.size);

  EXPECT_EQ(0U, getItemChunk(3000000000ULL, 2500000000ULL, 500000000ULL, 16384).size);
}

TEST(ItemChunk, rangeStartingBeyond4GB) {
  const auto c = getItemChunk(5000000000ULL, 4500000000ULL, 1000, 16384);
  EXPECT_EQ(4500001000ULL, c.offset);
  EXPECT_EQ(16384U, c.size);
}

TEST(ItemChunk, remainingSizeNotFittingIn32Bits) {
  // On 32-bit platforms, the remaining size must not be truncated to 32 bits
  // before being compared to maxChunkSize
  const uint64_t _4GB = 1ULL << 32;
  EXPECT_EQ(16384U, getItemChunk(_4GB, 0, 0, 16384).size);
  EXPECT_EQ(16384U, getItemChunk(_4GB + 100, 0, 0, 16384).size);
  EXPECT_EQ(16384U, getItemChunk(2 * _4GB, _4GB, 0, 16384).size);
}

TEST(ItemChunk, positionBeyondTheEndOfTheItem) {
  EXPECT_EQ(0U, getItemChunk(20077, 20000, 1000, 16384).size);
  EXPECT_EQ(0U, getItemChunk(3000000000ULL, 2500000000ULL, 600000000ULL, 16384).size);
}
