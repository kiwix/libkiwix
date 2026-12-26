#include "library_dumper.h"

#include <mustache.hpp>

#include "book.h"
#include "libkiwix-resources.h"
#include "tools.h"
#include "tools/base64.h"
#include "tools/otherTools.h"
#include "tools/stringTools.h"

namespace kiwix
{

namespace
{

std::string getIllustrationMimeTypeStr(const Book::Illustration& illustration)
{
  std::ostringstream result;

  const std::string& mimeType = illustration.getMimeType();
  result << mimeType;
  if ( !contains(mimeType, ";width=") ) {
      result << ";width=" << illustration.getWidth();
  }
  if ( !contains(mimeType, ";height=") ) {
      result << ";height=" << illustration.getHeight();
  }
  if ( !contains(mimeType, ";scale=") ) {
      result << ";scale=1";
  }
  return result.str();
}

/**
 * Get thumbnail <link> info for a book's illustrations that already have
 * (or, for the live catalog, are always given) an external url to fetch
 * their data from.
 *
 * Live catalog: keep every icon (its own endpoint can serve embedded or
 * remote data). File dump: keep only icons with an external url, since one
 * with no url has no server to serve its data from (see
 * getEmbeddedThumbnailLinks() for those instead).
 */
kainjow::mustache::list
getExternalThumbnailLinks(const Book& book, const std::string& endpointRoot,
  bool isLiveCatalog = true)
{
  kainjow::mustache::list thumbnailLinks;
  for ( const auto& illustration : book.getIllustrations() ) {
    if (!(isLiveCatalog || !illustration->getUrl().empty())) {
      continue;
    }
    const std::string iconSizeWidth = to_string(illustration->getWidth());
    // Book IDs do not contain special characters, so they are HTML-safe.
    // Therefore, no HTML encoding is required.
    const std::string thumbnailUrl = isLiveCatalog
    ? endpointRoot + "/illustration/" + kiwix::urlEncode(book.getId()) + "/?size=" + iconSizeWidth
    : illustration->getUrl();

    thumbnailLinks.push_back(kainjow::mustache::object{
      {"icon_mimetype", getIllustrationMimeTypeStr(*illustration)},
      {"icon_url", thumbnailUrl}
    });
  }

  return thumbnailLinks;
}

/**
 * Get thumbnail <link> info for a book's illustrations that have no
 * external url, rendering their data as a "data:" URI href
 * (OPDS 1.2 5.2.2), same as getExternalThumbnailLinks()'s external-url
 * links.
 *
 * Only applies to file dumps (never the live catalog, which serves embedded
 * data from its own endpoint instead) and only for icons without an external
 * url, i.e. those that would otherwise have no way to reach the reader.
 */
kainjow::mustache::list
getEmbeddedThumbnailLinks(const Book& book, bool isLiveCatalog = true)
{
  kainjow::mustache::list thumbnailLinks;
  if (isLiveCatalog) {
    return thumbnailLinks;
  }
  for ( const auto& illustration : book.getIllustrations() ) {
    if (!illustration->getUrl().empty()) {
      continue;
    }
    const std::string thumbnailData = illustration->getData();
    const std::string dataUri = thumbnailData.empty() ? ""
      : "data:" + illustration->getMimeType() + ";base64," + base64_encode(thumbnailData);
    thumbnailLinks.push_back(kainjow::mustache::object{
      {"icon_mimetype", getIllustrationMimeTypeStr(*illustration)},
      {"icon_url", dataUri}
    });
  }

  return thumbnailLinks;
}

std::string fromLinkKindToMimeType(Book::AcquisitionLinkKind kind)
{
  switch (kind) {
    case Book::AcquisitionLinkKind::META4:
      return "application/metalink4+xml";
    case Book::AcquisitionLinkKind::BITTORRENT:
      return "application/x-bittorrent";
    case Book::AcquisitionLinkKind::MAGNET:
      return "application/x-magnet";
    case Book::AcquisitionLinkKind::DIRECT:
      return "application/x-zim";
    default:
      break;
  }

  throw std::runtime_error("Unknown link kind");
}

std::string fromDigestTypeToName(Book::DigestType type)
{
  switch (type) {
    case Book::DigestType::MD5:
      return "md5";
    case Book::DigestType::SHA1:
      return "sha1";
    case Book::DigestType::SHA256:
      return "sha256";
    default:
      break;
  }

  throw std::runtime_error("Unknown digest type");
}

// The digests of the book, in the order of the DigestType enumerators.
kainjow::mustache::list getDigestData(const Book& book)
{
  kainjow::mustache::list digests;
  for (size_t i = 0; i < static_cast<size_t>(Book::DigestType::COUNT); ++i) {
    const auto type = static_cast<Book::DigestType>(i);
    const auto value = book.getDigest(type);
    if (!value.empty()) {
      digests.push_back(kainjow::mustache::object{
        {"type", fromDigestTypeToName(type)},
        {"value", value}
      });
    }
  }
  return digests;
}

kainjow::mustache::list getAcquisitionLinkData(const Book& book)
{
   kainjow::mustache::list acquisitionLinks;
    // Iterate in reverse so that the DIRECT (application/x-zim) link, which
    // has index 0, is emitted last. Older libkiwix versions ignore the link
    // type and keep the last open-access link with an absolute href as the
    // book's URL. With this order they still end up with the .zim URL rather
    // than a magnet/meta4/torrent one.
    for (size_t i = static_cast<size_t>(Book::AcquisitionLinkKind::COUNT); i-- > 0;) {
      const auto kind = static_cast<Book::AcquisitionLinkKind>(i);
      const auto& url = book.getUrl(kind);
      if (!url.empty()) {
        acquisitionLinks.push_back(kainjow::mustache::object{
          {"mimetype", fromLinkKindToMimeType(kind)},
          {"href", url}
        });
      }
    }
    return acquisitionLinks;
}

} // namespace


std::string fullEntryOpds(const Book& book,
                         const std::string& endpointRoot,
                         const std::string& contentAccessUrl,
                         const std::string& contentId,
                         const std::string& localPath,
                         bool isLiveCatalog)
{
    auto acqLinkData = getAcquisitionLinkData(book);
    const bool outputCatalogV2Variant = endsWith(endpointRoot, "/catalog/v2");
    if ( acqLinkData.size() > 1 && outputCatalogV2Variant ) {
      acqLinkData.erase(acqLinkData.begin(), acqLinkData.end() - 1);
    }
    const auto digests = getDigestData(book);
    const auto bookDate = book.getDate() + "T00:00:00Z";
    auto thumbnailLinks
      = getExternalThumbnailLinks(book, endpointRoot, isLiveCatalog);
    auto embeddedThumbnailLinks
      = getEmbeddedThumbnailLinks(book, isLiveCatalog);
    thumbnailLinks.insert(thumbnailLinks.end(),
      std::make_move_iterator(embeddedThumbnailLinks.begin()),
      std::make_move_iterator(embeddedThumbnailLinks.end()));
    const kainjow::mustache::object data{
      {"contentAccessUrl",  onlyAsNonEmptyMustacheValue(contentAccessUrl)},
      {"id", book.getId()},
      {"name", book.getName()},
      {"title", book.getTitle()},
      {"description", book.getDescription()},
      {"language", book.getCommaSeparatedLanguages()},
      {"content_id",  urlEncode(contentId)},
      {"updated", bookDate}, // XXX: this should be the entry update datetime
      {"book_date", bookDate},
      {"category", onlyAsNonEmptyMustacheValue(book.getCategory())},
      {"flavour", book.getFlavour()},
      {"title_id", onlyAsNonEmptyMustacheValue(book.getTitleId())},
      {"popularity", book.hasPopularity()
                       ? kainjow::mustache::data(to_string(book.getPopularity()))
                       : kainjow::mustache::data(false)},
      {"tags", book.getTags()},
      {"article_count", to_string(book.getArticleCount())},
      {"media_count", to_string(book.getMediaCount())},
      {"has_digests", !digests.empty()},
      {"digests", digests},
      {"author_name", book.getCreator()},
      {"publisher_name", book.getPublisher()},
      {"size", to_string(book.getSize())},
      {"thumbnailLinks", thumbnailLinks},
      {"acquisitionLinks", acqLinkData},
      {"local_path", onlyAsNonEmptyMustacheValue(localPath)},
    };

    const auto templateStr = outputCatalogV2Variant
                           ? RESOURCE::templates::catalog::v2::entry_xml
                           : RESOURCE::templates::catalog::v3::entry_xml;
    return render_template(templateStr, data);
}

/* Constructor */
LibraryDumper::LibraryDumper(const Library* library, const NameMapper* nameMapper)
  : library(library),
    nameMapper(nameMapper)
{
}
/* Destructor */
LibraryDumper::~LibraryDumper()
{
}

kainjow::mustache::list LibraryDumper::getCategoryData() const
{
  const auto now = gen_date_str();
  kainjow::mustache::list categoryData;
  for ( const auto& category : library->getBooksCategories() ) {
    const auto urlencodedCategoryName = urlEncode(category);
    categoryData.push_back(kainjow::mustache::object{
      {"name", category},
      {"urlencoded_name",  urlencodedCategoryName},
      {"updated", now},
      {"id", gen_uuid(libraryId + "/categories/" + urlencodedCategoryName)}
    });
  }
  return categoryData;
}

kainjow::mustache::list LibraryDumper::getLanguageData() const
{
  const auto now = gen_date_str();
  kainjow::mustache::list languageData;
  for ( const auto& langAndBookCount : library->getBooksLanguagesWithCounts() ) {
    const std::string languageCode = langAndBookCount.first;
    const int bookCount = langAndBookCount.second;
    const auto languageSelfName = getLanguageSelfName(languageCode);
    languageData.push_back(kainjow::mustache::object{
      {"lang_code",  languageCode},
      {"lang_self_name", languageSelfName},
      {"book_count", to_string(bookCount)},
      {"updated", now},
      {"id", gen_uuid(libraryId + "/languages/" + languageCode)}
    });
  }
  return languageData;
}

} // namespace kiwix
