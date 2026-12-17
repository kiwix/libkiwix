#include "../src/server/i18n_utils.h"
#include "gtest/gtest.h"

using namespace kiwix;

TEST(ParameterizedMessage, parameterlessMessages)
{
  {
    const ParameterizedMessage msg("404-page-title", {});

    EXPECT_EQ(msg.getText("en"),   "Content not found");
    EXPECT_EQ(msg.getText("test"), "[I18N TESTING] Not Found - Try Again");
  }

  {
    // Make sure that msgId influences the result of getText()
    const ParameterizedMessage msg("random-page-button-text", {});

    EXPECT_EQ(msg.getText("en"),   "Go to a randomly selected page");
    EXPECT_EQ(msg.getText("test"), "[I18N TESTING] I am tired of determinism");
  }

  {
    // Demonstrate that unwanted parameters are silently ignored
    const ParameterizedMessage msg("404-page-title", {{"abc", "xyz"}});

    EXPECT_EQ(msg.getText("en"),   "Content not found");
    EXPECT_EQ(msg.getText("test"), "[I18N TESTING] Not Found - Try Again");
  }
}

TEST(ParameterizedMessage, messagesWithParameters)
{
  {
    const ParameterizedMessage msg("filter-by-tag",
                                   {{"TAG", "scifi"}}
    );

    EXPECT_EQ(msg.getText("en"),   "Filter by tag \"scifi\"");
    EXPECT_EQ(msg.getText("test"), "Filter [I18N] by [TESTING] tag \"scifi\"");
  }

  {
    // Omitting expected parameters amounts to using empty values for them
    const ParameterizedMessage msg("filter-by-tag", {});

    EXPECT_EQ(msg.getText("en"),   "Filter by tag \"\"");
    EXPECT_EQ(msg.getText("test"), "Filter [I18N] by [TESTING] tag \"\"");
  }
}

TEST(I18n, translateBookCategory)
{

  EXPECT_EQ(translateBookCategory("en",   "ted"), "Ted");
  EXPECT_EQ(translateBookCategory("test", "ted"), "[I18N] Ted [TESTING]");

  EXPECT_EQ(translateBookCategory("en",   "stack_exchange"), "Stack Exchange");
  EXPECT_EQ(translateBookCategory("test", "stack_exchange"), "[I18N] Stack Exchange [TESTING]");

  // unknown categories are simply not translated
  EXPECT_EQ(translateBookCategory("en", "Qwerty"), "Qwerty");
  EXPECT_EQ(translateBookCategory("test", "Qwerty"), "Qwerty");
}

TEST(I18n, languageCodesWithSubtags)
{
  // Translations are keyed by the name of their file in static/skin/i18n
  // (e.g. pt-br.json), which is also the code used by the frontend.
  const std::string en = getTranslatedString("en", "404-page-title");
  EXPECT_NE(getTranslatedString("pt-br",   "404-page-title"), en);
  EXPECT_NE(getTranslatedString("zh-hans", "404-page-title"), en);
  EXPECT_NE(getTranslatedString("zh-hant", "404-page-title"), en);

  EXPECT_EQ(selectMostSuitableLanguage({{"pt-br", 1}}), "pt-br");
  EXPECT_EQ(selectMostSuitableLanguage({{"zh-hans", 1}}), "zh-hans");

  // The C++ identifier forms are not language codes
  EXPECT_EQ(getTranslatedString("pt_br", "404-page-title"), en);
  EXPECT_EQ(selectMostSuitableLanguage({{"pt_br", 1}}), "en");
}
