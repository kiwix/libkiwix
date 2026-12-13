/*
 * Copyright (C) 2022 Veloman Yunkan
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

// httplib.h includes the Windows headers, so it must come before
// path_testing_tools.h, whose S macro breaks a template in winnt.h.
#include "./httplib.h"
#include "gtest/gtest.h"
#include "../include/tools.h"
#include "../src/tools/otherTools.h"
#include "zim/suggestion_iterator.h"
#include "../src/server/i18n_utils.h"
#include "./path_testing_tools.h"

#include "../include/version.h"
#include "../src/tools/networkTools.h"

#include <chrono>
#include <ctime>
#include <regex>
#include <thread>

namespace
{

// Output generated via mustache templates sometimes contains end-of-line
// whitespace. This complicates representing the expected output of a unit-test
// as C++ raw strings in editors that are configured to delete EOL whitespace.
// A workaround is to put special markers (//EOLWHITESPACEMARKER) at the end
// of such lines in the expected output string and remove them at runtime.
// This is exactly what this function is for.
std::string removeEOLWhitespaceMarkers(const std::string& s)
{
  const std::regex pattern("//EOLWHITESPACEMARKER");
  return std::regex_replace(s, pattern, "");
}

} // unnamed namespace

#define CHECK_SUGGESTIONS(actual, expected) \
        EXPECT_EQ(actual, removeEOLWhitespaceMarkers(expected))

TEST(Suggestions, basicTest)
{
  kiwix::Suggestions s;
  CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  //EOLWHITESPACEMARKER
]
)EXPECTEDJSON"
  );

  s.add(zim::SuggestionItem("Title", "/PATH", "Snippet"));

  CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "Title",
    "label" : "Snippet",
    "kind" : "path"
      , "path" : "/PATH"
  }
]
)EXPECTEDJSON"
  );

  s.add(zim::SuggestionItem("Title Without Snippet", "/P/a/t/h"));
  s.addFTSearchSuggestion("en", "kiwi");

  CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "Title",
    "label" : "Snippet",
    "kind" : "path"
      , "path" : "/PATH"
  },
  {
    "value" : "Title Without Snippet",
    "label" : "Title Without Snippet",
    "kind" : "path"
      , "path" : "/P/a/t/h"
  },
  {
    "value" : "kiwi ",
    "label" : "containing &apos;kiwi&apos;...",
    "kind" : "pattern"
    //EOLWHITESPACEMARKER
  }
]
)EXPECTEDJSON"
  );
}

TEST(Suggestions, specialCharHandling)
{
  // HTML special symbols (<, >, &, ", and ') must be HTML-escaped
  // Backslash symbols (\) must be duplicated.
  const std::string SYMBOLS("\t\n\r" R"(\<>&'"~!@#$%^*()_+`-=[]{}|:;,.?)");
  {
    kiwix::Suggestions s;
    s.add(zim::SuggestionItem("Title with "   + SYMBOLS,
                              "Path with "    + SYMBOLS,
                              "Snippet with " + SYMBOLS));

    CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "Title with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?",
    "label" : "Snippet with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?",
    "kind" : "path"
      , "path" : "Path with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?"
  }
]
)EXPECTEDJSON"
    );
  }

  {
    kiwix::Suggestions s;
    s.add(zim::SuggestionItem("Snippetless title with " + SYMBOLS,
                              "Path with " + SYMBOLS));

    CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "Snippetless title with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?",
    "label" : "Snippetless title with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?",
    "kind" : "path"
      , "path" : "Path with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?"
  }
]
)EXPECTEDJSON"
    );
  }

  {
    kiwix::Suggestions s;
    s.addFTSearchSuggestion("eng", "text with " + SYMBOLS);

    CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "text with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.? ",
    "label" : "containing &apos;text with \t\n\r\\&lt;&gt;&amp;&apos;&quot;~!@#$%^*()_+`-=[]{}|:;,.?&apos;...",
    "kind" : "pattern"
    //EOLWHITESPACEMARKER
  }
]
)EXPECTEDJSON"
    );
  }
}

TEST(Suggestions, fulltextSearchSuggestionIsTranslated)
{
  kiwix::Suggestions s;
  s.addFTSearchSuggestion("it", "kiwi");

  CHECK_SUGGESTIONS(s.getJSON(),
R"EXPECTEDJSON([
  {
    "value" : "kiwi ",
    "label" : "contenente &apos;kiwi&apos;...",
    "kind" : "pattern"
    //EOLWHITESPACEMARKER
  }
]
)EXPECTEDJSON"
  );
}

std::string toString(const kiwix::LangPreference& x)
{
  std::ostringstream oss;
  oss << "{" << x.lang << ", " << x.preference << "}";
  return oss.str();
}

std::string toString(const kiwix::UserLangPreferences& prefs) {
  std::ostringstream oss;
  for ( const auto& x : prefs )
    oss << toString(x);
  return oss.str();
}

TEST(I18n, parseUserLanguagePreferences)
{
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("")),
      ""
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("*")),
      "{*, 1}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("fr")),
      "{fr, 1}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("fr-CH")),
      "{fr-CH, 1}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("fr, en-US")),
      "{fr, 1}{en-US, 1}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;q=0.5")),
      "{ru, 0.5}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("fr-CH,ru;q=0.5")),
      "{fr-CH, 1}{ru, 0.5}"
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;q=0.5, *;q=0.1")),
      "{ru, 0.5}{*, 0.1}"
  );

  // rejected input
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;")),
      ""
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;q")),
      ""
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;q=")),
      ""
  );
  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("ru;0.8")),
      ""
  );

  EXPECT_EQ(toString(kiwix::parseUserLanguagePreferences("fr,ru;0.8,en;q=0.5")),
      "{fr, 1}{en, 0.5}"
  );
}

#include "../include/tools.h"

TEST(networkTools, getNetworkInterfacesIPv4Or6)
{
  for ( const auto& kv : kiwix::getNetworkInterfacesIPv4Or6() ) {
    std::cout << kv.first << " : IPv4 addr = " << kv.second.addr
                          << " ; IPv6 addr = " << kv.second.addr6
                          << std::endl;
  }
}

TEST(networkTools, interfaceAddressCollections)
{
  kiwix::NetworkInterfaceAddresses interfaces;
  kiwix::addNetworkInterfaceAddress(interfaces, "lo", "127.0.0.1", false);
  kiwix::addNetworkInterfaceAddress(interfaces, "lo", "10.255.255.254", false);
  kiwix::addNetworkInterfaceAddress(interfaces, "lo", "::1", true);
  kiwix::addNetworkInterfaceAddress(interfaces, "lo", "2001:db8::1", true);
  kiwix::addNetworkInterfaceAddress(interfaces, "lo", "fe80::1", true, true);
  kiwix::addNetworkInterfaceAddress(interfaces, "eth0", "192.168.1.2", false);

  EXPECT_EQ(interfaces.at("lo").ipv4,
            (std::vector<std::string>{"127.0.0.1", "10.255.255.254"}));
  EXPECT_EQ(interfaces.at("lo").ipv6,
            (std::vector<std::string>{"::1", "2001:db8::1"}));
  EXPECT_EQ(interfaces.at("eth0").ipv4,
            (std::vector<std::string>{"192.168.1.2"}));
  const auto compatibility = kiwix::lastAddresses(interfaces.at("lo"));
  EXPECT_EQ(compatibility.addr, "10.255.255.254");
  EXPECT_EQ(compatibility.addr6, "2001:db8::1");
  EXPECT_TRUE(kiwix::hasNetworkInterfaceAddress(interfaces, "127.0.0.1"));
  EXPECT_TRUE(kiwix::hasNetworkInterfaceAddress(interfaces, "10.255.255.254"));
  EXPECT_TRUE(kiwix::hasNetworkInterfaceAddress(interfaces, "2001:db8::1"));
  EXPECT_FALSE(kiwix::hasNetworkInterfaceAddress(interfaces, "192.0.2.99"));
}

TEST(networkTools, getNetworkInterfaces)
{
  for ( const auto& kv : kiwix::getNetworkInterfaces() ) {
    std::cout << kv.first << " : IPv4 addr = " << kv.second << std::endl;
  }
}

TEST(networkTools, getBestPublicIps)
{
  std::cout << "getBestPublicIps(): " << "[" << kiwix::getBestPublicIps().addr << ", " << kiwix::getBestPublicIps().addr6 << "]" << std::endl;
  std::cout << "getBestPublicIp(): " << kiwix::getBestPublicIp() << std::endl;
}

namespace
{

std::string libkiwixVersion()
{
  for ( const auto& lib : kiwix::getVersions() ) {
    if ( lib.first == "libkiwix" ) {
      return lib.second;
    }
  }
  return "";
}

} // unnamed namespace

namespace
{

// Run kiwix::download() against a local server and return the User-Agent it sent.
std::string userAgentSentByDownload()
{
  httplib::Server server;
  std::string userAgent;
  server.Get("/", [&](const httplib::Request& req, httplib::Response& res) {
    userAgent = req.get_header_value("User-Agent");
    res.set_content("ok", "text/plain");
  });
  const int port = server.bind_to_any_port("127.0.0.1");
  EXPECT_GT(port, 0);
  std::thread serverThread([&]() { server.listen_after_bind(); });
  // stop() is a no-op until the server is running.
  while ( !server.is_running() ) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  const std::string url = "http://127.0.0.1:" + std::to_string(port) + "/";
  std::string body;
  EXPECT_NO_THROW(body = kiwix::download(url));

  server.stop();
  serverThread.join();
  EXPECT_EQ(body, "ok");
  return userAgent;
}

// Restore the default User-Agent when a test that changes it ends.
struct UserAgentReset
{
  ~UserAgentReset() { kiwix::setUserAgent(""); }
};

} // unnamed namespace

TEST(networkTools, downloadSendsKiwixUserAgent)
{
  const std::string defaultUserAgent = "kiwix/" + libkiwixVersion() + " (libkiwix)";
  EXPECT_EQ(kiwix::getUserAgent(), defaultUserAgent);
  EXPECT_EQ(userAgentSentByDownload(), defaultUserAgent);
}

TEST(networkTools, setUserAgent)
{
  const UserAgentReset reset;
  kiwix::setUserAgent("kiwix/2.4.0 (desktop-linux)");
  EXPECT_EQ(kiwix::getUserAgent(), "kiwix/2.4.0 (desktop-linux)");
  EXPECT_EQ(userAgentSentByDownload(), "kiwix/2.4.0 (desktop-linux)");

  // An empty User-Agent restores the default
  kiwix::setUserAgent("");
  const std::string defaultUserAgent = "kiwix/" + libkiwixVersion() + " (libkiwix)";
  EXPECT_EQ(kiwix::getUserAgent(), defaultUserAgent);
  EXPECT_EQ(userAgentSentByDownload(), defaultUserAgent);
}

TEST(pathTools, resolveContentOrigin)
{
  {
    const auto origin = kiwix::resolveContentOrigin("https://library.kiwix.org/catalog/v2/entries");
    ASSERT_EQ(origin.urlHost, "https://library.kiwix.org");
    ASSERT_EQ(origin.baseDir, "");
  }
  {
    const auto origin = kiwix::resolveContentOrigin("http://example.com");
    ASSERT_EQ(origin.urlHost, "http://example.com");
    ASSERT_EQ(origin.baseDir, "");
  }
  {
    const auto origin = kiwix::resolveContentOrigin("https://library.kiwix.org/");
    ASSERT_EQ(origin.urlHost, "https://library.kiwix.org");
    ASSERT_EQ(origin.baseDir, "");
  }
  {
    // removeLastPathElement() (which this delegates to for local paths)
    // normalizes away the leading "." component - see
    // pathTools.normalizePartsRelative above.
    const auto origin = kiwix::resolveContentOrigin(P3(".","test","lib.xml"));
    ASSERT_EQ(origin.urlHost, "");
    ASSERT_EQ(origin.baseDir, "test");
  }
  {
    const auto origin = kiwix::resolveContentOrigin(A2("data","library.opds"));
    ASSERT_EQ(origin.urlHost, "");
    ASSERT_EQ(origin.baseDir, A1("data"));
  }
#ifdef _WIN32
  {
    const auto origin = kiwix::resolveContentOrigin("C:\\data\\library.opds");
    ASSERT_EQ(origin.urlHost, "");
    ASSERT_EQ(origin.baseDir, "C:\\data");
  }
#endif
{
  const auto origin = kiwix::resolveContentOrigin("");
  ASSERT_EQ(origin.urlHost, "");
  ASSERT_EQ(origin.baseDir, "");
}
}

namespace
{

std::string formatTime(std::time_t t, bool utc)
{
  std::tm tm{};
#ifdef _WIN32
  if (utc) {
    gmtime_s(&tm, &t);
  } else {
    localtime_s(&tm, &t);
  }
#else
  if (utc) {
    gmtime_r(&t, &tm);
  } else {
    localtime_r(&t, &tm);
  }
#endif
  char buf[32];
  // The trailing Z is part of the contract of gen_date_str(), not of the
  // clock we are formatting.
  std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
  return buf;
}

class ScopedTz
{
 public:
  explicit ScopedTz(const char* tz)
  {
    const char* previous = std::getenv("TZ");
    m_hadPrevious = previous != nullptr;
    if (m_hadPrevious) {
      m_previous = previous;
    }
#ifdef _WIN32
    _putenv_s("TZ", tz);
    _tzset();
#else
    setenv("TZ", tz, 1);
    tzset();
#endif
  }

  ~ScopedTz()
  {
#ifdef _WIN32
    if (m_hadPrevious) {
      _putenv_s("TZ", m_previous.c_str());
    } else {
      _putenv("TZ=");
    }
    _tzset();
#else
    if (m_hadPrevious) {
      setenv("TZ", m_previous.c_str(), 1);
    } else {
      unsetenv("TZ");
    }
    tzset();
#endif
  }

 private:
  bool m_hadPrevious;
  std::string m_previous;
};

}  // namespace

// gen_date_str() is written into OPDS <updated> fields with a trailing Z,
// which means UTC. A timezone east of UTC makes a local-time stamp disagree
// with the real UTC stamp (often on the calendar day as well).
TEST(OtherTools, genDateStrIsUtc)
{
  const ScopedTz tz("XXX-14");
  const std::time_t before = std::time(nullptr);
  const std::string generated = kiwix::gen_date_str();
  const std::time_t after = std::time(nullptr);

  ASSERT_GE(after, before);
  bool clocksDiffer = false;
  bool matchesUtc = false;
  for (std::time_t t = before; t <= after; ++t) {
    const std::string utc = formatTime(t, true);
    const std::string local = formatTime(t, false);
    if (utc != local) {
      clocksDiffer = true;
    }
    if (generated == utc) {
      matchesUtc = true;
    }
  }

  ASSERT_TRUE(clocksDiffer) << "timezone override did not change local time";
  EXPECT_TRUE(matchesUtc) << "generated=\"" << generated << "\" utc=\""
                          << formatTime(before, true) << "\" local=\""
                          << formatTime(before, false) << "\"";
}
