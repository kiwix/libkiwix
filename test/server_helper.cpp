#include "../src/server/request_context.h"
#include <limits>

#include <mustache.hpp>
#include "gtest/gtest.h"
#include "../src/tools/stringTools.h"

namespace {
  struct ExpectedPage {
    ExpectedPage(const std::string& label, unsigned int start, bool current)
     : label(label),
       start(start),
       current(current)
    {}

    testing::AssertionResult isEqual(const kainjow::mustache::data& data) {
      if (!data.is_object()
         || data.get("label") == nullptr
         || data.get("start") == nullptr
         || data.get("current") == nullptr) {
        return testing::AssertionFailure() << "data is not a valid object";
      }

      if (data.get("label")->string_value() != label) {
        return testing::AssertionFailure() << data.get("label")->string_value()
                                           << " is not equal to "
                                           << label;
      }

      if (data.get("start")->string_value() != kiwix::to_string(start)) {
        return testing::AssertionFailure() << data.get("start")->string_value()
                                           << " is not equal to "
                                           << kiwix::to_string(start);
      }

      if (current && !data.get("current")->is_true()) {
        return testing::AssertionFailure() << "data is not true";
      }
      if (!current && !data.get("current")->is_false()) {
        return testing::AssertionFailure() << "data is not false";
      }
      return testing::AssertionSuccess();
    }

    std::string label;
    unsigned int start;
    bool current;
  };

  class ExpectedPages : public std::vector<ExpectedPage>
  {
    public:
      ExpectedPages(std::vector<ExpectedPage>&& v)
        : std::vector<ExpectedPage>(v)
      {}

      testing::AssertionResult isEqual(const kainjow::mustache::data& data) {
        if (empty()) {
          if (data.is_empty_list()) {
            return testing::AssertionSuccess();
          } else {
            return testing::AssertionFailure() << "data is not an empty list.";
          }
        }

        if (! data.is_non_empty_list()) {
          return testing::AssertionFailure() << "data is not a non empty list.";
        }
        auto& data_pages = data.list_value();
        if (size() != data_pages.size()) {
          return testing::AssertionFailure() << "data (size " << data_pages.size() << ")"
                                             << " and expected (size " << size() << ")"
                                             << " must have the same size";
        }
        auto it1 = begin();
        auto it2 = data_pages.begin();
        while (it1!=end()) {
          auto result = it1->isEqual(*it2);
          if(!result) {
            return result;
          }
          it1++; it2++;
        }
        return testing::AssertionSuccess();
      }
  };
}

namespace kiwix {
kainjow::mustache::data buildPagination(
  unsigned int pageLength,
  unsigned int resultsCount,
  unsigned int resultsStart
);
}

TEST(SearchRenderer, buildPagination) {
  {
    auto pagination = kiwix::buildPagination(10, 0, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_false());
    ASSERT_TRUE(ExpectedPages({}).isEqual(*pagination.get("pages")));
  }
  {
    auto pagination = kiwix::buildPagination(10, 1, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_false());
    ASSERT_TRUE(ExpectedPages({}).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 10, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_false());
    ASSERT_TRUE(ExpectedPages({}).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 11, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, true},
      {"2", 10, false},
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 20, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, true},
      {"2", 10, false},
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 21, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, true},
      {"2", 10, false},
      {"3", 20, false}
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 21, 11);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, false},
      {"2", 10, true},
      {"3", 20, false}
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 21, 21);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, false},
      {"2", 10, false},
      {"3", 20, true}
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 200, 0);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"1", 0, true},
      {"2", 10, false},
      {"3", 20, false},
      {"4", 30, false},
      {"5", 40, false},
      {"▶", 190, false}
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 200, 105);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"◀", 0, false},
      {"7", 60, false},
      {"8", 70, false},
      {"9", 80, false},
      {"10", 90, false},
      {"11", 100, true},
      {"12", 110, false},
      {"13", 120, false},
      {"14", 130, false},
      {"15", 140, false},
      {"▶", 190, false}
    }).isEqual(*pagination.get("pages")));
  }

  {
    auto pagination = kiwix::buildPagination(10, 200, 199);
    ASSERT_EQ(pagination.get("itemsPerPage")->string_value(), "10");
    ASSERT_TRUE(pagination.get("hasPages")->is_true());
    ASSERT_TRUE(ExpectedPages({
      {"◀", 0, false},
      {"16", 150, false},
      {"17", 160, false},
      {"18", 170, false},
      {"19", 180, false},
      {"20", 190, true}
    }).isEqual(*pagination.get("pages")));
  }
}



TEST(RequestContext, optionalArgumentDefaults)
{
  const kiwix::RequestContext request(
      "/search", 0, "GET", "1.1", {},
      {{"empty", ""}, {"bare", nullptr}, {"zero", "0"}});

  unsigned value = 42;

  EXPECT_FALSE(request.get_optional_argument("missing", value));
  EXPECT_EQ(value, 42u);

  EXPECT_FALSE(request.get_optional_argument("empty", value));
  EXPECT_EQ(value, 42u);

  EXPECT_FALSE(request.get_optional_argument("bare", value));
  EXPECT_EQ(value, 42u);

  EXPECT_EQ(request.get_optional_param("missing", 10u), 10u);
  EXPECT_EQ(request.get_optional_param("empty", 10u), 10u);

  EXPECT_TRUE(request.get_optional_argument("zero", value));
  EXPECT_EQ(value, 0u);

  EXPECT_EQ(request.get_optional_param(
      "empty", std::string("default")), "");
}

TEST(RequestContext, optionalArgumentBoundaries)
{
  const auto maxValue =
      std::to_string(std::numeric_limits<unsigned>::max());
  const auto overflow = maxValue + "0";

  const kiwix::RequestContext request(
      "/search", 0, "GET", "1.1", {},
      {
        {"maximum", maxValue.c_str()},
        {"overflow", overflow.c_str()},
        {"fraction", "0.1"},
        {"suffix", "297mm"},
        {"whitespace", " "},
        {"negative", "-1"}
      });

  EXPECT_EQ(request.get_optional_param("maximum", 0u),
            std::numeric_limits<unsigned>::max());

  for (const auto& name : {
      "overflow", "fraction", "suffix", "whitespace"
  }) {
    SCOPED_TRACE(name);

    unsigned value = 42;

    EXPECT_THROW(
        request.get_optional_argument(name, value),
        kiwix::InvalidQueryParameter);

    EXPECT_EQ(value, 42u);
  }

  EXPECT_EQ(request.get_optional_param("negative", 0L), -1L);
}

TEST(RequestContext, optionalArgumentDuplicateValues)
{
  const kiwix::RequestContext request(
      "/search", 0, "GET", "1.1", {},
      {
        {"validFirst", "5"},
        {"validFirst", "invalid"},
        {"invalidFirst", "invalid"},
        {"invalidFirst", "5"},
        {"emptyFirst", ""},
        {"emptyFirst", "5"}
      });

  EXPECT_EQ(request.get_optional_param("validFirst", 10u), 5u);

  EXPECT_THROW(
      request.get_optional_param("invalidFirst", 10u),
      kiwix::InvalidQueryParameter);

  EXPECT_EQ(request.get_optional_param("emptyFirst", 10u), 10u);
}


TEST(RequestContext, optionalFloatingPointArguments)
{
  const kiwix::RequestContext request(
      "/search", 0, "GET", "1.1", {},
      {
        {"decimal", "-12.5"},
        {"scientific", "1e2"},
        {"nan", "nan"},
        {"infinity", "inf"},
        {"overflow", "1e100"}
      });

  EXPECT_FLOAT_EQ(request.get_optional_param("decimal", 0.0f), -12.5f);
  EXPECT_FLOAT_EQ(request.get_optional_param("scientific", 0.0f), 100.0f);

  for (const auto& name : {"nan", "infinity", "overflow"}) {
    SCOPED_TRACE(name);
    EXPECT_THROW(request.get_optional_param(name, 0.0f),
                 kiwix::InvalidQueryParameter);
  }
}
