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

#include "library.h"
#include "book.h"
#include "libxml_dumper.h"
#include "library_dumper.h"

#include "tools.h"
#include "tools/pathTools.h"
#include "tools/stringTools.h"
#include "tools/otherTools.h"
#include "tools/concurrent_cache.h"

#include <pugixml.hpp>
#include <algorithm>
#include <set>
#include <cmath>
#include <numeric>
#include <unicode/locid.h>
#include <xapian.h>

namespace kiwix
{



namespace
{

std::string iso639_3ToXapian(const std::string& lang) {
  return icu::Locale(lang.c_str()).getLanguage();
};

std::string normalizeText(const std::string& text)
{
  return removeAccents(text);
}

// The popularity assumed (when sorting) for the books with unknown popularity
constexpr uint32_t DEFAULT_POPULARITY = 50;

uint32_t getPopularityOrDefault(const Book& book)
{
  return book.hasPopularity() ? book.getPopularity() : DEFAULT_POPULARITY;
}

// Slots of the values stored in the book DB documents (used for sorting)
enum BookDBValueSlot : Xapian::valueno
{
  POPULARITY_SLOT,
  DATE_SLOT
};

bool booksReferToTheSameArchive(const Book& book1, const Book& book2)
{
  return book1.isPathValid()
      && book2.isPathValid()
      && book1.getPath() == book2.getPath();
}

} // unnamed namespace

template<typename Key, typename Value>
class MultiKeyCache: public ConcurrentCache<std::set<Key>, Value>
{
  public:
    explicit MultiKeyCache(size_t maxEntries)
      : ConcurrentCache<std::set<Key>, Value>(maxEntries)
    {}

    bool drop(const Key& key)
    {
      std::unique_lock<std::mutex> l(this->lock_);
      bool removed = false;
      for(auto& cache_key: this->impl_.keys()) {
        if(cache_key.find(key)!=cache_key.end()) {
          removed |= this->impl_.drop(cache_key);
        }
      }
      return removed;
    }
};

unsigned int
Library::getBookCount_not_protected(const bool localBooks, const bool remoteBooks) const
{
  unsigned int result = 0;
  for (auto& pair: m_books) {
    auto& book = pair.second;
    if ((!book.getPath().empty() && localBooks)
        || (nonEmptyAcquisitionLinksCount(book) > 0 && remoteBooks)) {
      ++result;
    }
  }
  return result;
}

LibraryPtr Library::create()
{
  return LibraryPtr(new Library());
}

/* Constructor */
Library::Library()
  : mp_archiveCache(new ArchiveCache(std::max(getEnvVar<int>("KIWIX_ARCHIVE_CACHE_SIZE", 4), 1))),
    mp_searcherCache(new SearcherCache(std::max(getEnvVar<int>("KIWIX_SEARCHER_CACHE_SIZE", 4), 1))),
    m_bookDB(new Xapian::WritableDatabase("", Xapian::DB_BACKEND_INMEMORY))
{
}

/* Destructor */
Library::~Library() = default;

bool Library::addBook(const Book& book)
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  ++m_revision;
  /* Try to find it */
  updateBookDB(book);
  try {
    auto& oldbook = m_books.at(book.getId());
    if ( ! booksReferToTheSameArchive(oldbook, book) ) {
      dropCache(book.getId());
    }
    oldbook.update(book);
    oldbook.lastUpdatedRevision = m_revision;
    return false;
  } catch (std::out_of_range&) {
    auto& newEntry = m_books[book.getId()];
    static_cast<Book&>(newEntry) = book;
    newEntry.lastUpdatedRevision = m_revision;
    size_t new_cache_size = std::max<size_t>(4, static_cast<size_t>(std::ceil(getBookCount_not_protected(true, true)*0.1)));
    if (getEnvVar<int>("KIWIX_ARCHIVE_CACHE_SIZE", -1) <= 0) {
      mp_archiveCache->setMaxSize(new_cache_size);
    }
    if (getEnvVar<int>("KIWIX_SEARCHER_CACHE_SIZE", -1) <= 0) {
      mp_searcherCache->setMaxSize(new_cache_size);
    }
    return true;
  }
}

void Library::addBookmark(const Bookmark& bookmark)
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  m_bookmarks.push_back(bookmark);
}

bool Library::removeBookmark(const std::string& zimId, const std::string& url)
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  for(auto it=m_bookmarks.begin(); it!=m_bookmarks.end(); it++) {
    if (it->getBookId() == zimId && it->getUrl() == url) {
      m_bookmarks.erase(it);
      return true;
    }
  }
  return false;
}

std::tuple<int, int> Library::migrateBookmarks(MigrationMode migrationMode) {
  std::set<std::string> sourceBooks;
  int invalidBookmarks = 0;
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for(auto& bookmark:m_bookmarks) {
      if (m_books.find(bookmark.getBookId()) == m_books.end()) {
        invalidBookmarks += 1;
        sourceBooks.insert(bookmark.getBookId());
      }
    }
  }
  int changed = 0;
  for(auto& sourceBook:sourceBooks) {
    changed += migrateBookmarks(sourceBook, migrationMode);
  }
  return std::make_tuple(changed, invalidBookmarks);
}

std::string Library::getBestFromBookCollection(BookIdCollection books, const Bookmark& bookmark, MigrationMode migrationMode) const {
  // This function try to get the best book for a bookmark from a book collection.
  // It assumes that all books in the collection are "acceptable".
  // (this definiton is not clear but for now it is book's name is equal to bookmark's bookName)
  //
  // The algorithm first sort the colletion by "flavour equality" and date.
  // "flavour equality" is if book's flavour is same that bookmark's flavour (let's say "flavourA" here)
  // So we have the sorted collection:
  // - flavourA, date 5
  // - flavourA, date 4
  // - flavourB, date 6
  // - flavourC, date 5
  // - flavourB, date 3
  //
  // Then, depending of migrationMode:
  // - If ALLOW_DOWNGRADE => take the first one
  // - If UPGRADE_ONLY => loop on books until we find a book newer than bookmark.
  //   So if bookmark date is 5 => flavourB, date 6
  //      if bookmark date is 4 => flavourA, date 5
  //      if bookmark date is 7 => No book

  if (books.empty()) {
    return "";
  }

  sort(books, DATE, false);
  std::stable_sort(books.begin(), books.end(), [&](const std::string& bookId1, const std::string& bookId2) {
    const auto& book1 = getBookById(bookId1);
    const auto& book2 = getBookById(bookId2);
    bool same_flavour1 = book1.getFlavour() == bookmark.getBookFlavour();
    bool same_flavour2 = book2.getFlavour() == bookmark.getBookFlavour();
    // return True if bookId1 is before bookId2, ie if same_flavour1 and not same_flavour2
    return same_flavour1 > same_flavour2;
  });

  if (migrationMode == ALLOW_DOWNGRADE) {
    return books[0];
  } else {
    for (const auto& bookId: books) {
      const auto& book = getBookById(bookId);
      if (book.getDate() >= bookmark.getDate()) {
        return bookId;
      }
    }
  }

  return "";
}

std::string remove_quote(std::string input) {
  std::replace(input.begin(), input.end(), '"', ' ');
  return input;
}

std::string Library::getBestTargetBookId(const std::string& bookName, const std::string& preferedFlavour, const std::string& minDate) const {
  // Let's reuse our algorithm based on bookmark.
  MigrationMode migrationMode = UPGRADE_ONLY;
  auto bookmark = Bookmark();
  bookmark.setBookName(bookName);
  bookmark.setBookFlavour(preferedFlavour);

  if (minDate.empty()) {
    migrationMode = ALLOW_DOWNGRADE;
  } else {
    bookmark.setDate(minDate);
  }

  return getBestTargetBookId(bookmark, migrationMode);
}

std::string Library::getBestTargetBookId(const Bookmark& bookmark, MigrationMode migrationMode) const {
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  // Search for a existing book with the same name
  auto book_filter = Filter();
  if (!bookmark.getBookName().empty()) {
    book_filter.name(bookmark.getBookName());
  } else {
    // We don't have a name stored (older bookmarks)
    // Fallback on title (All bookmarks should have one, but let's be safe against wrongly filled bookmark)
    if (bookmark.getBookTitle().empty()) {
        // No bookName nor bookTitle, no way to find target book.
        return "";
    }
    book_filter.query("title:\"" + remove_quote(bookmark.getBookTitle()) + "\"");
  }
  auto targetBooks = filter(book_filter);
  auto bestBook = getBestFromBookCollection(targetBooks, bookmark, migrationMode);
  if (bestBook.empty()) {
    try {
      getBookById(bookmark.getBookId());
      return bookmark.getBookId();
    } catch (std::out_of_range&) {}
  }
  return bestBook;
}

int Library::migrateBookmarks(const std::string& sourceBookId, MigrationMode migrationMode) {
  std::lock_guard<std::recursive_mutex> lock(m_mutex);

  Bookmark firstBookmarkToChange;
  for(auto& bookmark:m_bookmarks) {
    if (bookmark.getBookId() == sourceBookId) {
      firstBookmarkToChange = bookmark;
      break;
    }
  }

  if (firstBookmarkToChange.getBookId().empty()) {
    return 0;
  }

  std::string betterBook = getBestTargetBookId(firstBookmarkToChange, migrationMode);

  if (betterBook.empty()) {
    return 0;
  }

  return migrateBookmarks(sourceBookId, betterBook);
}

int Library::migrateBookmarks(const std::string& sourceBookId, const std::string& targetBookId) {
  if (sourceBookId == targetBookId) {
    return 0;
  }
  int changed = 0;
  for (auto& bookmark:m_bookmarks) {
    if (bookmark.getBookId() == sourceBookId) {
      bookmark.setBookId(targetBookId);
      changed +=1;
    }
  }
  return changed;
}


void Library::dropCache(const std::string& id)
{
  mp_archiveCache->drop(id);
  mp_searcherCache->drop(id);
}

bool Library::removeBookById(const std::string& id)
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  m_bookDB->delete_document("Q" + id);
  dropCache(id);
  // We do not change the cache size here
  // Most of the time, the book is remove in case of library refresh, it is
  // often associated with addBook calls (which will properly set the cache size)
  // Having a too big cache is not a problem here (or it would have been before)
  // (And setMaxSize doesn't actually reduce the cache size, extra cached items
  //  will be removed in put or getOrPut).
  const bool bookWasRemoved = m_books.erase(id) == 1;
  if ( bookWasRemoved ) {
    ++m_revision;
  }
  return bookWasRemoved;
}

Library::Revision Library::getRevision() const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  return m_revision;
}

uint32_t Library::removeBooksNotUpdatedSince(Revision libraryRevision)
{
  BookIdCollection booksToRemove;
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for ( const auto& entry : m_books) {
      if ( entry.second.lastUpdatedRevision <= libraryRevision ) {
        booksToRemove.push_back(entry.first);
      }
    }
  }

  uint32_t countOfRemovedBooks = 0;
  for ( const auto& id : booksToRemove ) {
    if ( removeBookById(id) )
      ++countOfRemovedBooks;
  }
  return countOfRemovedBooks;
}

const Book& Library::getBookById(const std::string& id) const
{
  // XXX: Doesn't make sense to lock this operation since it cannot
  // XXX: guarantee thread-safety because of its return type
  return m_books.at(id);
}

Book Library::getBookByIdThreadSafe(const std::string& id) const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  return getBookById(id);
}

const Book& Library::getBookByPath(const std::string& path) const
{
  // XXX: Doesn't make sense to lock this operation since it cannot
  // XXX: guarantee thread-safety because of its return type
  for(auto& it: m_books) {
    auto& book = it.second;
    if (book.getPath() == path)
      return book;
  }
  std::ostringstream ss;
  ss << "No book with path " << path << " in the library." << std::endl;
  throw std::out_of_range(ss.str());
}

std::shared_ptr<zim::Archive> Library::getArchiveById(const std::string& id)
{
  try {
    return mp_archiveCache->getOrPut(id,
    [&](){
      auto book = getBookById(id);
      if (!book.isPathValid()) {
        throw std::invalid_argument("");
      }
      return std::make_shared<zim::Archive>(book.getPath());
    });
  } catch (std::invalid_argument&) {
    return nullptr;
  }
}

std::shared_ptr<ZimSearcher> Library::getSearcherByIds(const BookIdSet& ids)
{
  assert(!ids.empty());
  try {
    return mp_searcherCache->getOrPut(ids,
    [&](){
      std::vector<zim::Archive> archives;
      for(auto& id:ids) {
        auto archive = getArchiveById(id);
        if(!archive) {
          throw std::invalid_argument("");
        }
        archives.push_back(*archive);
      }
      return std::make_shared<ZimSearcher>(zim::Searcher(archives));
    });
  } catch (std::invalid_argument&) {
    return nullptr;
  }
}

unsigned int Library::getBookCount(const bool localBooks,
                                   const bool remoteBooks) const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  return getBookCount_not_protected(localBooks, remoteBooks);
}

bool Library::writeAsOPDS(const std::string& path) const
{
  return writeTextFile(path, dumpOpds(path));
}

bool Library::writeBookmarksToFile(const std::string& path) const
{
  LibXMLDumper dumper(this);
  // NOTE: LibXMLDumper::dumpLibXMLBookmark uses Library in a thread-safe way
  const std::string xml = dumper.dumpLibXMLBookmark();
  return writeTextFile(path, xml);
}

Library::AttributeCounts Library::getBookAttributeCounts(BookStrPropMemFn p) const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  AttributeCounts propValueCounts;

  for (const auto& pair: m_books) {
    const auto& book = pair.second;
    propValueCounts[(book.*p)()] += 1;
  }
  return propValueCounts;
}

std::vector<std::string> Library::getBookPropValueSet(BookStrPropMemFn p) const
{
  std::vector<std::string> result;
  for ( const auto& kv : getBookAttributeCounts(p) ) {
    result.push_back(kv.first);
  }
  return result;
}

std::vector<std::string> Library::getBooksLanguages() const
{
  std::vector<std::string> langs;
  for ( const auto& langAndCount : getBooksLanguagesWithCounts() ) {
    langs.push_back(langAndCount.first);
  }
  return langs;
}

Library::AttributeCounts Library::getBooksLanguagesWithCounts() const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  AttributeCounts langsWithCounts;

  for (const auto& pair: m_books) {
    const auto& book = pair.second;
    for ( const auto& lang : book.getLanguages() ) {
      ++langsWithCounts[lang];
    }
  }
  return langsWithCounts;
}

std::vector<std::string> Library::getBooksCategories() const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  std::set<std::string> categories;

  for (const auto& pair: m_books) {
    const auto& book = pair.second;
    const auto& c = book.getCategory();
    if ( !c.empty() ) {
      categories.insert(c);
    }
  }

  return std::vector<std::string>(categories.begin(), categories.end());
}

std::vector<std::string> Library::getBooksCreators() const
{
  return getBookPropValueSet(&Book::getCreator);
}

std::vector<std::string> Library::getBooksPublishers() const
{
  return getBookPropValueSet(&Book::getPublisher);
}

const std::vector<kiwix::Bookmark> Library::getBookmarks(bool onlyValidBookmarks) const
{
  if (!onlyValidBookmarks) {
    return m_bookmarks;
  }
  std::vector<kiwix::Bookmark> validBookmarks;
  auto booksId = getBooksIds();
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  for(auto& bookmark:m_bookmarks) {
    if (std::find(booksId.begin(), booksId.end(), bookmark.getBookId()) != booksId.end()) {
      validBookmarks.push_back(bookmark);
    }
  }
  return validBookmarks;
}

Library::BookIdCollection Library::getBooksIds() const
{
  // No book may be removed before the ids are sorted
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  auto bookIds = getBooksIdsSortedById();
  sortByOrderOfAddition(bookIds);
  return bookIds;
}

Library::BookIdCollection Library::getBooksIdsSortedById() const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  BookIdCollection bookIds;

  for (auto& pair: m_books) {
    bookIds.push_back(pair.first);
  }

  return bookIds;
}


void Library::updateBookDB(const Book& book)
{
  Xapian::Stem stemmer;
  Xapian::TermGenerator indexer;
  const auto langs = book.getLanguages();
  if ( langs.size() == 1 ) {
    try {
      stemmer = Xapian::Stem(iso639_3ToXapian(langs[0]));
      indexer.set_stemmer(stemmer);
      indexer.set_stemming_strategy(Xapian::TermGenerator::STEM_SOME);
    } catch (...) {}
  }
  Xapian::Document doc;
  indexer.set_document(doc);

  const std::string title = normalizeText(book.getTitle());
  const std::string desc = normalizeText(book.getDescription());

  // Index title and description without prefixes for general search
  indexer.index_text(title);
  indexer.increase_termpos();
  indexer.index_text(desc);

  // Index all fields for field-based search
  indexer.index_text(title, 1, "S");
  indexer.index_text(desc,  1, "XD");
  for ( const auto& lang : langs ) {
    indexer.index_text(lang,  1, "L");
  }
  indexer.index_text(normalizeText(book.getCreator()),   1, "A");
  indexer.index_text(normalizeText(book.getPublisher()), 1, "XP");
  doc.add_term("XN"+normalizeText(book.getName()));
  doc.add_boolean_term("XF" + normalizeText(book.getFlavour()));
  if ( !book.getTitleId().empty() ) {
    doc.add_boolean_term("XI" + normalizeText(book.getTitleId()));
  }
  doc.add_term("XC" + normalizeText(book.getCategory()));

  for ( const auto& tag : split(normalizeText(book.getTags()), ";") ) {
    doc.add_boolean_term("XT" + tag);
    if ( tag[0] != '_' ) {
      indexer.increase_termpos();
      indexer.index_text(tag);
    }
  }

  const std::string idterm = "Q" + book.getId();
  doc.add_boolean_term(idterm);

  doc.add_value(POPULARITY_SLOT, Xapian::sortable_serialise(getPopularityOrDefault(book)));
  // Dates are in the YYYY-MM-DD format, so they can be compared as strings
  doc.add_value(DATE_SLOT, book.getDate());

  doc.set_data(book.getId());

  m_bookDB->replace_document(idterm, doc);
}

namespace
{

bool willSelectEverything(const Xapian::Query& query)
{
  return query.get_type() == Xapian::Query::LEAF_MATCH_ALL;
}


// Words of the query that are not explicitly assigned to a field (with the
// "field:" syntax) are searched in the title, description and (public) tags
// of the books or, if defaultToTitlesOnly is true, only in their titles.
// Words explicitly assigned to a field are not affected by this flag.
Xapian::Query buildXapianQueryFromFilterQuery(const Filter& filter,
                                              bool defaultToTitlesOnly = false)
{
  if ( !filter.hasQuery() || filter.getQuery().empty() ) {
    // This is a thread-safe way to construct an equivalent of
    // a Xapian::Query::MatchAll query
    return Xapian::Query(std::string());
  }

  Xapian::QueryParser queryParser;
  queryParser.set_default_op(Xapian::Query::OP_AND);
  queryParser.add_prefix("title", "S");
  queryParser.add_prefix("description", "XD");
  queryParser.add_prefix("name", "XN");
  queryParser.add_prefix("flavour", "XF");
  queryParser.add_boolean_prefix("category", "XC");
  queryParser.add_prefix("lang", "L");
  queryParser.add_prefix("publisher", "XP");
  queryParser.add_prefix("creator", "A");
  queryParser.add_prefix("tag", "XT");
  const auto partialQueryFlag = filter.queryIsPartial()
                              ? Xapian::QueryParser::FLAG_PARTIAL
                              : 0;
  // Language assumed for the query is not known for sure so stemming
  // is not applied
  //queryParser.set_stemmer(Xapian::Stem(iso639_3ToXapian(???)));
  //queryParser.set_stemming_strategy(Xapian::QueryParser::STEM_SOME);
  const auto flags = Xapian::QueryParser::FLAG_PHRASE
                   | Xapian::QueryParser::FLAG_LOVEHATE
                   | Xapian::QueryParser::FLAG_WILDCARD
                   | partialQueryFlag;
  const std::string defaultPrefix = defaultToTitlesOnly ? "S" : "";
  return queryParser.parse_query(normalizeText(filter.getQuery()), flags, defaultPrefix);
}

Xapian::Query nameQuery(const std::string& name)
{
  return Xapian::Query("XN" + normalizeText(name));
}

Xapian::Query flavourQuery(const std::string& name)
{
  return Xapian::Query("XF" + normalizeText(name));
}

Xapian::Query titleIdQuery(const std::string& titleId)
{
  return Xapian::Query("XI" + normalizeText(titleId));
}

Xapian::Query multipleParamQuery(const std::string& commaSeparatedList, const std::string& prefix)
{
  Xapian::Query q;
  bool firstIteration = true;
  for ( const auto& elem : kiwix::split(commaSeparatedList, ",") ) {
    const Xapian::Query singleQuery(prefix + normalizeText(elem));
    if ( firstIteration ) {
      q = singleQuery;
      firstIteration = false;
    } else {
      q = Xapian::Query(Xapian::Query::OP_OR, q, singleQuery);
    }
  }
  return q;
}

Xapian::Query categoryQuery(const std::string& commaSeparatedCategoryList)
{
  return multipleParamQuery(commaSeparatedCategoryList, "XC");
}

Xapian::Query langQuery(const std::string& commaSeparatedLanguageList)
{
  return multipleParamQuery(commaSeparatedLanguageList, "L");
}

Xapian::Query publisherQuery(const std::string& publisher)
{
  Xapian::QueryParser queryParser;
  queryParser.set_default_op(Xapian::Query::OP_OR);
  queryParser.set_stemming_strategy(Xapian::QueryParser::STEM_NONE);
  const auto flags = 0;
  const auto q = queryParser.parse_query(normalizeText(publisher), flags, "XP");
  return Xapian::Query(Xapian::Query::OP_PHRASE, q.get_terms_begin(), q.get_terms_end(), q.get_length());
}

Xapian::Query creatorQuery(const std::string& creator)
{
  Xapian::QueryParser queryParser;
  queryParser.set_default_op(Xapian::Query::OP_OR);
  queryParser.set_stemming_strategy(Xapian::QueryParser::STEM_NONE);
  const auto flags = 0;
  const auto q = queryParser.parse_query(normalizeText(creator), flags, "A");
  return Xapian::Query(Xapian::Query::OP_PHRASE, q.get_terms_begin(), q.get_terms_end(), q.get_length());
}

Xapian::Query tagsQuery(const Filter::Tags& acceptTags, const Filter::Tags& rejectTags)
{
  Xapian::Query q = Xapian::Query(std::string());
  if (!acceptTags.empty()) {
    for ( const auto& tag : acceptTags )
      q &= Xapian::Query("XT" + normalizeText(tag));
  }

  if (!rejectTags.empty()) {
    for ( const auto& tag : rejectTags )
      q = Xapian::Query(Xapian::Query::OP_AND_NOT, q, "XT" + normalizeText(tag));
  }
  return q;
}

// Combines the given free text query with the other criteria of the filter
Xapian::Query buildXapianQuery(const Filter& filter, Xapian::Query q)
{
  if ( filter.hasName() ) {
    q = Xapian::Query(Xapian::Query::OP_AND, q, nameQuery(filter.getName()));
  }
  if ( filter.hasFlavour() )  {
    q = Xapian::Query(Xapian::Query::OP_AND, q, flavourQuery(filter.getFlavour()));
  }
  if ( filter.hasTitleId() )  {
    q = Xapian::Query(Xapian::Query::OP_AND, q, titleIdQuery(filter.getTitleId()));
  }
  if ( filter.hasCategory() ) {
    q = Xapian::Query(Xapian::Query::OP_AND, q, categoryQuery(filter.getCategory()));
  }
  if ( filter.hasLang() ) {
    q = Xapian::Query(Xapian::Query::OP_AND, q, langQuery(filter.getLang()));
  }
  if ( filter.hasPublisher() ) {
    q = Xapian::Query(Xapian::Query::OP_AND, q, publisherQuery(filter.getPublisher()));
  }
  if ( filter.hasCreator() ) {
    q = Xapian::Query(Xapian::Query::OP_AND, q, creatorQuery(filter.getCreator()));
  }
  if ( !filter.getAcceptTags().empty() || !filter.getRejectTags().empty() ) {
    const auto tq = tagsQuery(filter.getAcceptTags(), filter.getRejectTags());
    q = Xapian::Query(Xapian::Query::OP_AND, q, tq);;
  }
  return q;
}

Xapian::Query buildXapianQuery(const Filter& filter)
{
  return buildXapianQuery(filter, buildXapianQueryFromFilterQuery(filter));
}

Library::BookIdCollection getBookIdsFromMSet(const Xapian::MSet& results)
{
  Library::BookIdCollection bookIds;
  for ( auto it = results.begin(); it != results.end(); ++it ) {
    bookIds.push_back(it.get_document().get_data());
  }
  return bookIds;
}

} // unnamed namespace

Library::BookIdCollection Library::filterViaBookDB(const Filter& filter, FilterResultOrder order) const
{
  if ( order == FilterResultOrder::TITLE_MATCHES_THEN_POPULARITY ) {
    return sortedFilterViaBookDB(filter);
  }

  const auto query = buildXapianQuery(filter);

  if ( willSelectEverything(query) )
    return getBooksIdsSortedById();

  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  Xapian::Enquire enquire(*m_bookDB);
  enquire.set_query(query);
  return getBookIdsFromMSet(enquire.get_mset(0, m_books.size()));
}

Library::BookIdCollection
Library::sortedFilterViaBookDB(const Filter& filter) const
{
  // The books matching the free text query (if any) are split into tiers.
  // Within a tier they are ordered by decreasing popularity, then newest
  // first. The criteria other than the free text query only select books.
  std::vector<Xapian::Query> tiers;
  if ( filter.hasQuery() && !filter.getQuery().empty() ) {
    const auto allMatches = buildXapianQueryFromFilterQuery(filter);
    // 1st tier: the query matches the title of the book. The whole query
    // must match too, else a word excluded with "-" would only be excluded
    // from the titles.
    const auto titleMatches = Xapian::Query(Xapian::Query::OP_AND,
                                            allMatches,
                                            buildXapianQueryFromFilterQuery(filter, /*defaultToTitlesOnly=*/true));
    // 2nd tier: the other matches (description, tags, explicit fields)
    const auto otherMatches = Xapian::Query(Xapian::Query::OP_AND_NOT,
                                            allMatches,
                                            titleMatches);
    tiers.push_back(buildXapianQuery(filter, titleMatches));
    tiers.push_back(buildXapianQuery(filter, otherMatches));
  } else {
    tiers.push_back(buildXapianQuery(filter));
  }

  Xapian::MultiValueKeyMaker popularityThenDate;
  popularityThenDate.add_value(POPULARITY_SLOT, /*reverse=*/true);
  popularityThenDate.add_value(DATE_SLOT, /*reverse=*/true);

  BookIdCollection bookIds;
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  for ( const auto& tier : tiers ) {
    Xapian::Enquire enquire(*m_bookDB);
    enquire.set_query(tier);
    enquire.set_sort_by_key(&popularityThenDate, false);
    const auto ids = getBookIdsFromMSet(enquire.get_mset(0, m_books.size()));
    bookIds.insert(bookIds.end(), ids.begin(), ids.end());
  }
  return bookIds;
}

Library::BookIdCollection Library::filter(const Filter& filter) const
{
  // No book may be removed before the ids are sorted
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  auto bookIds = this->filter(filter, FilterResultOrder::UNSPECIFIED);
  sortByOrderOfAddition(bookIds);
  return bookIds;
}

Library::BookIdCollection Library::filter(const Filter& filter, FilterResultOrder order) const
{
  BookIdCollection result;
  const auto preliminaryResult = filterViaBookDB(filter, order);
  std::lock_guard<std::recursive_mutex> lock(m_mutex);
  for(auto id : preliminaryResult) {
    if(filter.accept(m_books.at(id))) {
      result.push_back(id);
    }
  }
  return result;
}

namespace
{

// Reorders bookIds according to keys (keys[i] being the sort key of
// bookIds[i]). Books with equal keys keep their relative order.
template<class Key>
void sortByKeys(Library::BookIdCollection& bookIds,
                const std::vector<Key>& keys,
                bool ascending)
{
  std::vector<size_t> order(bookIds.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](size_t i, size_t j) {
    return ascending ? keys[i] < keys[j] : keys[j] < keys[i];
  });

  Library::BookIdCollection sortedBookIds;
  sortedBookIds.reserve(bookIds.size());
  for (const size_t i : order) {
    sortedBookIds.push_back(std::move(bookIds[i]));
  }
  bookIds = std::move(sortedBookIds);
}

} // unnamed namespace

void Library::sortByOrderOfAddition(BookIdCollection& bookIds) const
{
  std::vector<Revision> keys;
  keys.reserve(bookIds.size());
  for (const auto& id : bookIds) {
    // Each call of addBook() results in a new revision of the library
    keys.push_back(m_books.at(id).lastUpdatedRevision);
  }
  sortByKeys(bookIds, keys, /*ascending=*/true);
}

void Library::sort(BookIdCollection& bookIds, supportedListSortBy sort, bool ascending) const
{
  // The sort keys are fetched (under the lock) once per book, then the
  // sorting runs on that copy of data without holding the lock.
  const auto sortBy = [&](auto getKey) {
    std::vector<decltype(getKey(std::declval<const Book&>()))> keys;
    keys.reserve(bookIds.size());
    {
      std::lock_guard<std::recursive_mutex> lock(m_mutex);
      for (const auto& id : bookIds) {
        keys.push_back(getKey(m_books.at(id)));
      }
    }
    sortByKeys(bookIds, keys, ascending);
  };

  switch(sort) {
    case TITLE:
      sortBy([](const Book& b) { return b.getTitle(); });
      break;
    case SIZE:
      sortBy([](const Book& b) { return b.getSize(); });
      break;
    case DATE:
      sortBy([](const Book& b) { return b.getDate(); });
      break;
    case CREATOR:
      sortBy([](const Book& b) { return b.getCreator(); });
      break;
    case PUBLISHER:
      sortBy([](const Book& b) { return b.getPublisher(); });
      break;
    case POPULARITY:
      sortBy([](const Book& b) { return getPopularityOrDefault(b); });
      break;
    default:
      break;
  }
}


Filter::Filter()
  : activeFilters(0),
    _maxSize(0)
{};

#define FLAG(x) (1 << x)
enum filterTypes {
  NONE = 0,
  _LOCAL = FLAG(0),
  _REMOTE = FLAG(1),
  _NOLOCAL = FLAG(2),
  _NOREMOTE = FLAG(3),
  _VALID = FLAG(4),
  _NOVALID = FLAG(5),
  ACCEPTTAGS = FLAG(6),
  REJECTTAGS = FLAG(7),
  LANG = FLAG(8),
  _PUBLISHER = FLAG(9),
  _CREATOR = FLAG(10),
  MAXSIZE = FLAG(11),
  QUERY = FLAG(12),
  NAME = FLAG(13),
  CATEGORY = FLAG(14),
  FLAVOUR = FLAG(15),
  TITLEID = FLAG(16),
};

Filter& Filter::local(bool accept)
{
  if (accept) {
    activeFilters |= _LOCAL;
    activeFilters &= ~_NOLOCAL;
  } else {
    activeFilters |= _NOLOCAL;
    activeFilters &= ~_LOCAL;
  }
  return *this;
}

Filter& Filter::remote(bool accept)
{
  if (accept) {
    activeFilters |= _REMOTE;
    activeFilters &= ~_NOREMOTE;
  } else {
    activeFilters |= _NOREMOTE;
    activeFilters &= ~_REMOTE;
  }
  return *this;
}

Filter& Filter::valid(bool accept)
{
  if (accept) {
    activeFilters |= _VALID;
    activeFilters &= ~_NOVALID;
  } else {
    activeFilters |= _NOVALID;
    activeFilters &= ~_VALID;
  }
  return *this;
}

Filter& Filter::acceptTags(const Tags& tags)
{
  _acceptTags = tags;
  activeFilters |= ACCEPTTAGS;
  return *this;
}

Filter& Filter::rejectTags(const Tags& tags)
{
  _rejectTags = tags;
  activeFilters |= REJECTTAGS;
  return *this;
}

Filter& Filter::category(std::string category)
{
  _category = category;
  activeFilters |= CATEGORY;
  return *this;
}

Filter& Filter::lang(std::string lang)
{
  _lang = lang;
  activeFilters |= LANG;
  return *this;
}

Filter& Filter::publisher(std::string publisher)
{
  _publisher = publisher;
  activeFilters |= _PUBLISHER;
  return *this;
}

Filter& Filter::creator(std::string creator)
{
  _creator = creator;
  activeFilters |= _CREATOR;
  return *this;
}

Filter& Filter::maxSize(size_t maxSize)
{
  _maxSize = maxSize;
  activeFilters |= MAXSIZE;
  return *this;
}

Filter& Filter::query(std::string query, bool partial)
{
  _query = query;
  _queryIsPartial = partial;
  activeFilters |= QUERY;
  return *this;
}

Filter& Filter::name(std::string name)
{
  _name = name;
  activeFilters |= NAME;
  return *this;
}

Filter& Filter::flavour(std::string flavour)
{
  _flavour = flavour;
  activeFilters |= FLAVOUR;
  return *this;
}

Filter& Filter::titleId(std::string titleId)
{
  _titleId = titleId;
  activeFilters |= TITLEID;
  return *this;
}

Filter& Filter::clearLang()
{
  activeFilters &= ~LANG;
  return *this;
}

Filter& Filter::clearCategory()
{
  activeFilters &= ~CATEGORY;
  return *this;
}

#define ACTIVE(X) (activeFilters & (X))
#define FILTER(TAG, TEST) if (ACTIVE(TAG) && !(TEST)) { return false; }
bool Filter::hasQuery() const
{
  return ACTIVE(QUERY);
}

bool Filter::hasName() const
{
  return ACTIVE(NAME);
}

bool Filter::hasCategory() const
{
  return ACTIVE(CATEGORY);
}

bool Filter::hasLang() const
{
  return ACTIVE(LANG);
}

bool Filter::hasPublisher() const
{
  return ACTIVE(_PUBLISHER);
}

bool Filter::hasCreator() const
{
  return ACTIVE(_CREATOR);
}

bool Filter::hasFlavour() const
{
  return ACTIVE(FLAVOUR);
}

bool Filter::hasTitleId() const
{
  return ACTIVE(TITLEID);
}


bool Filter::accept(const Book& book) const
{
  auto local = !book.getPath().empty();
  FILTER(_LOCAL, local)
  FILTER(_NOLOCAL, !local)

  auto valid = book.isPathValid();
  FILTER(_VALID, valid)
  FILTER(_NOVALID, !valid)

  auto remote = nonEmptyAcquisitionLinksCount(book) > 0;
  FILTER(_REMOTE, remote)
  FILTER(_NOREMOTE, !remote)

  FILTER(MAXSIZE, book.getSize() <= _maxSize)

  return true;
}

std::string Library::dumpOpds(const std::string& outputPath) const
{
  std::lock_guard<std::recursive_mutex> lock(m_mutex);

  const auto baseDir = kiwix::removeLastPathElement(outputPath);

  std::ostringstream ss;
  ss << R"(<?xml version="1.0" encoding="UTF-8"?>
<feed xmlns="http://www.w3.org/2005/Atom"
      xmlns:dc="http://purl.org/dc/terms/"
      xmlns:kiwix="https://kiwix.org/namespace/opds"
      xmlns:opds="https://specs.opds.io/opds-1.2">
)";

  for (auto& pair: m_books) {
    const Book& book = pair.second;
    // Local/offline dump: the book's own id is used as the content id, there
    // is no content-access URL to link to (no server involved), and the
    // book's local path is safe to expose as an acquisition link, written
    // relative to baseDir (the directory of the output file).
    const std::string localPath = book.getPath().empty()
        ? ""
        : computeRelativePath(baseDir, book.getPath());
    ss << fullEntryOpds(book,
                        /*endpointRoot=*/"",
                        /*contentAccessUrl=*/"",
                        /*contentId=*/book.getId(),
                        localPath,
                        /*isLiveCatalog=*/false);
  }

  ss << "</feed>\n";
  return ss.str();
}

}
