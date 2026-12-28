#include "html_dumper.h"
#include "tools/stringTools.h"
#include "libkiwix-resources.h"
#include "tools/otherTools.h"
#include "tools.h"
#include "tools/regexTools.h"
#include "server/i18n_utils.h"

namespace kiwix
{

/* Constructor */
HTMLDumper::HTMLDumper(const Library* library, const NameMapper* nameMapper)
  : LibraryDumper(library, nameMapper)
{
}
/* Destructor */
HTMLDumper::~HTMLDumper()
{
}

namespace {

std::string humanFriendlyTitle(std::string title)
{
  std::string humanFriendlyString = replaceRegex(title, "_", " ");
  humanFriendlyString[0] = toupper(humanFriendlyString[0]);
  return humanFriendlyString;
}

kainjow::mustache::object getLangTag(const std::vector<std::string>& bookLanguages) {
  std::string langShortString = "";
  std::string langFullString = "???";

  //if more than 1 languages then show "mul" else show the language
  if(bookLanguages.size() > 1) {
    std::vector<std::string> mulLanguages;
    langShortString = "mul";
    for (const auto& lang : bookLanguages) {
      const std::string fullLang = getLanguageSelfName(lang);
      mulLanguages.push_back(fullLang);
    }
    langFullString = kiwix::join(mulLanguages, ",");
  } else if(bookLanguages.size() == 1) {
    langShortString = bookLanguages[0];
    langFullString = getLanguageSelfName(langShortString);
  }

  kainjow::mustache::object langTag;
    langTag["langShortString"] = langShortString;
    langTag["langFullString"] = langFullString;
  return langTag;
}

kainjow::mustache::list getTagList(std::string tags)
{
  const auto tagsList = kiwix::split(tags, ";", true, false);
  kainjow::mustache::list finalTagList;
  for (auto tag : tagsList) {
  if (tag[0] != '_')
    finalTagList.push_back(kainjow::mustache::object{
      {"tag", tag}
    });
  }
  return finalTagList;
}

} // unnamed namespace

std::string HTMLDumper::dumpPlainHTML(kiwix::Filter filter) const
{
  kainjow::mustache::list booksData;
  // As in /catalog/v3: the books whose title matches the query first, the
  // most popular ones first within these two groups
  const auto filteredBooks = library->filter(filter, FilterResultOrder::TITLE_MATCHES_THEN_POPULARITY);
  const auto searchQuery = filter.getQuery();
  auto languages = getLanguageData();
  auto categories = getCategoryData();

  for (auto &category : categories) {
    const auto categoryName = category.get("name")->string_value();
    if (categoryName == filter.getCategory()) {
      category["selected"] = true;
    }
    category["hf_name"] = humanFriendlyTitle(categoryName);
  }

  for (auto &language : languages) {
    if (language.get("lang_code")->string_value() == filter.getLang()) {
      language["selected"] = true;
    }
    const auto langSelfName = language.get("lang_self_name")->string_value();
    language["lang_self_name"] = kiwix::ucFirst(langSelfName);
  }

  for ( const auto& bookId : filteredBooks ) {
    const auto bookObj = library->getBookById(bookId);
    const auto bookTitle = bookObj.getTitle();
    std::string contentId = "";
    try {
      contentId = urlEncode(nameMapper->getNameForId(bookId));
    } catch (...) {}
    const auto bookDescription = bookObj.getDescription();
    const auto bookIconUrl = rootLocation + "/catalog/v3/illustration/" + bookId +  "/?size=48";
    const auto tags = bookObj.getTags();
    // The no-JS download page this flag's link leads to lists whichever
    // acquisition links the book has, so it is available if there is any.
    const bool downloadAvailable = nonEmptyAcquisitionLinksCount(bookObj) > 0;
    const auto langTagObj = getLangTag(bookObj.getLanguages());
    std::string faviconAttr = "style=background-image:url(" + bookIconUrl + ")";
    booksData.push_back(kainjow::mustache::object{
      {"id", contentId},
      {"title", bookTitle},
      {"description", bookDescription},
      {"langTag", langTagObj},
      {"faviconAttr", faviconAttr},
      {"tagList", getTagList(tags)},
      {"downloadAvailable", downloadAvailable}
    });
  }

  auto getTranslation = i18n::GetTranslatedStringWithMsgId(m_userLang);

  const auto translations = kainjow::mustache::object{
                    getTranslation("search"),
                    getTranslation("download"),
                    getTranslation("count-of-matching-books", {{"COUNT", to_string(filteredBooks.size())}}),
                    getTranslation("book-filtering-all-categories"),
                    getTranslation("book-filtering-all-languages"),
                    getTranslation("powered-by-kiwix-html"),
                    getTranslation("welcome-to-kiwix-server"),
                    getTranslation("preview-book"),
                    getTranslation("welcome-page-overzealous-filter", {{"URL", "?lang="}})
  };

  return render_template(
             RESOURCE::templates::no_js_library_page_html,
             kainjow::mustache::object{
               {"root", rootLocation},
               {"contentAccessUrl", onlyAsNonEmptyMustacheValue(contentAccessUrl)},
               {"books", booksData },
               {"searchQuery", searchQuery},
               {"languages", languages},
               {"categories", categories},
               {"noResults", filteredBooks.size() == 0},
               {"translations", translations}
             }
  );
}

} // namespace kiwix
