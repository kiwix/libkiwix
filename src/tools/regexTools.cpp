/*
 * Copyright 2011 Emmanuel Engelhart <kelson@kiwix.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU  General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
 * MA 02110-1301, USA.
 */

#include <tools/regexTools.h>

#include <unicode/regex.h>
#include <unicode/unistr.h>

#include <memory>
#include <map>
#include <stdexcept>
#include <mutex>

static std::map<std::string, std::shared_ptr<icu::RegexPattern>> regexCache;
static std::mutex regexLock;

std::unique_ptr<icu::RegexMatcher> buildMatcher(const std::string& regex, icu::UnicodeString& content)
{
  std::shared_ptr<icu::RegexPattern> pattern;
  {
    std::lock_guard<std::mutex> l(regexLock);
    auto it = regexCache.find(regex);
    if (it == regexCache.end()) {
      UErrorCode status = U_ZERO_ERROR;
      UParseError pe;
      auto uregex = icu::UnicodeString::fromUTF8(regex);
      pattern.reset(icu::RegexPattern::compile(uregex, UREGEX_CASE_INSENSITIVE, pe, status));
      if (U_FAILURE(status) || !pattern)
        throw std::invalid_argument(u_errorName(status));
      regexCache.emplace(regex, pattern);
    } else {
      pattern = it->second;
    }
  }
  UErrorCode status = U_ZERO_ERROR;
  std::unique_ptr<icu::RegexMatcher> matcher(pattern->matcher(content, status));
  if (U_FAILURE(status) || !matcher)
    throw std::runtime_error(u_errorName(status));
  return matcher;
}

bool matchRegex(const std::string& content, const std::string& regex)
{
  auto ucontent = icu::UnicodeString::fromUTF8(content);
  auto matcher = buildMatcher(regex, ucontent);
  return matcher->find();
}

std::string replaceRegex(const std::string& content,
                         const std::string& replacement,
                         const std::string& regex)
{
  auto ureplacement = icu::UnicodeString::fromUTF8(replacement);
  auto ucontent = icu::UnicodeString::fromUTF8(content);
  auto matcher = buildMatcher(regex, ucontent);
  UErrorCode status = U_ZERO_ERROR;
  auto uresult = matcher->replaceAll(ureplacement, status);
  std::string tmp;
  uresult.toUTF8String(tmp);
  return tmp;
}
