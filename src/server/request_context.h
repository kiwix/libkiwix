/*
 * Copyright 2009-2016 Emmanuel Engelhart <kelson@kiwix.org>
 * Copyright 2017 Matthieu Gautier<mgautier@kymeria.fr>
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


#ifndef REQUEST_CONTEXT_H
#define REQUEST_CONTEXT_H

#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <stdexcept>
#include <type_traits>
#include <cmath>

#include "byte_range.h"
#include "../tools/stringTools.h"

extern "C" {
#include "microhttpd_wrapper.h"
}

namespace kiwix {

enum class RequestMethod {
    GET,
    HEAD,
    POST,
    PUT,
    DELETE_,
    CONNECT,
    OPTIONS,
    TRACE,
    PATCH,
    OTHER
};

class KeyError : public std::runtime_error {};
class IndexError: public std::runtime_error {};

class InvalidQueryParameter : public std::runtime_error {
  public:
    explicit InvalidQueryParameter(const std::string& name)
      : std::runtime_error(
          "Invalid value for query parameter " + name + ".")
    {}
};


class RequestContext {
  public: // types
    typedef std::vector<std::pair<const char*, const char*>> NameValuePairs;

  public: // functions
    RequestContext(const std::string& fullUrl,  // URI-decoded
                   int rootPrefixLength,
                   const std::string& method,
                   const std::string& version,
                   const NameValuePairs& headers,
                   const NameValuePairs& queryArgs);

    ~RequestContext();

    void print_debug_info() const;

    bool is_valid_url() const;

    std::string get_header(const std::string& name) const;
    template<typename T=std::string>
    T get_argument(const std::string& name) const {
        return extractFromString<T>(get_argument(name));
    }

    std::vector<std::string> get_arguments(const std::string& name) const {
      return arguments.at(name);
    }

    template<class T>
    bool get_optional_argument(const std::string& name, T& value) const
    {
      const auto it = arguments.find(name);
      if (it == arguments.end()) {
        return false;
      }

      const auto& rawValue = it->second.front();

      // Preserve empty optional numeric parameters for OpenSearch clients.
      if constexpr (std::is_arithmetic_v<T>) {
        if (rawValue.empty()) {
          return false;
        }
      }

      try {
        const auto parsed = extractFromString<T>(rawValue);
        if constexpr (std::is_floating_point_v<T>) {
          if (!std::isfinite(parsed)) {
            throw InvalidQueryParameter(name);
          }
        }
        value = parsed;
      } catch (const std::invalid_argument&) {
        throw InvalidQueryParameter(name);
      }
      return true;
    }

    template<class T>
    T get_optional_param(const std::string& name, T default_value) const
    {
      get_optional_argument(name, default_value);
      return default_value;
    }


    RequestMethod get_method() const;
    std::string get_url() const;
    std::string get_root() const;
    std::string get_url_part(int part) const;
    std::string get_full_url() const;

    std::string get_query() const { return queryString; }

    template<class F>
    std::string get_query(F filter, bool mustEncode) const {
      std::string q;
      const char* sep = "";
      auto encode = [=](const std::string& value) { return mustEncode?urlEncode(value):value; };
      for ( const auto& a : arguments ) {
        if (!filter(a.first)) {
          continue;
        }
        for (const auto& v: a.second) {
          q += sep + encode(a.first) + '=' + encode(v);
          sep = "&";
        }
      }
      return q;
    }

    ByteRange get_range() const;

    bool can_compress() const { return acceptEncodingGzip; }

    std::string get_user_language() const;
    std::string get_requested_format() const;

  private: // types
    struct UserLanguage
    {
      enum SelectorKind
      {
        QUERY_PARAM,
        ACCEPT_LANGUAGE_HEADER,
        DEFAULT
      };

      SelectorKind selectedBy;
      std::string  lang;
    };

  private: // data
    const std::string fullUrl; // URI-decoded
    const int rootPrefixLength;
    RequestMethod method;
    std::string version;
    unsigned long long requestIndex;

    bool acceptEncodingGzip;

    ByteRange byteRange_;
    std::map<std::string, std::string> headers;
    std::map<std::string, std::vector<std::string>> arguments;
    std::string queryString;
    UserLanguage userlang;

  private: // functions
    UserLanguage determine_user_language() const;

    void add_header(const char* name, const char* value);
    void add_argument(const char* name, const char* value);
};

template<> std::string RequestContext::get_argument(const std::string& name) const;

}

#endif //REQUEST_CONTEXT_H
