/*
 * Copyright 2021 Veloman Yunkan <veloman.yunkan@gmail.com>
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

#include "internalServer.h"

#include "library.h"
#include "opds_dumper.h"
#include "request_context.h"
#include "response.h"
#include "tools/otherTools.h"
#include "libkiwix-resources.h"

#include <mustache.hpp>

#include <string>
#include <vector>

namespace kiwix {

namespace
{

enum OPDSResponseKind
{
  OPDS_ENTRY,
  OPDS_NAVIGATION_FEED,
  OPDS_ACQUISITION_FEED
};

const std::string opdsMimeType[] = {
  "application/atom+xml;type=entry;profile=opds-catalog;charset=utf-8",
  "application/atom+xml;profile=opds-catalog;kind=navigation;charset=utf-8",
  "application/atom+xml;profile=opds-catalog;kind=acquisition;charset=utf-8"
};

} // unnamed namespace

OPDSDumper InternalServer::getOPDSDumper() const
{
  kiwix::OPDSDumper opdsDumper(mp_library.get(), mp_nameMapper.get());
  opdsDumper.setRootLocation(m_root);
  opdsDumper.setLibraryId(getLibraryId());
  setContentAccessUrl(opdsDumper);
  return opdsDumper;
}

std::unique_ptr<Response> InternalServer::handle_catalog(const RequestContext& request)
{
  if (m_verbose.load()) {
    printf("** running handle_catalog");
  }

  std::string url;
  try {
    url  = request.get_url_part(1);
  } catch (const std::out_of_range&) {
    return UrlNotFoundResponse(request);
  }

  if (url == "v2" || url == "v3") {
    return handle_catalog_v(request);
  }

  return UrlNotFoundResponse(request);
}

std::unique_ptr<Response> InternalServer::handle_catalog_v(const RequestContext& request)
{
  if (m_verbose.load()) {
    printf("** running handle_catalog_v");
  }

  std::string url;
  try {
    url  = request.get_url_part(2);
  } catch (const std::out_of_range&) {
    return UrlNotFoundResponse(request);
  }

  const std::string endpointVersion = request.get_url_part(1);

  if (url == "root.xml") {
    return handle_catalog_v_root(request);
  } else if (url == "searchdescription.xml") {
    const std::string endpoint_root = m_root + "/catalog/" + endpointVersion;
    const auto& templateStr = endpointVersion == "v2"
                            ? RESOURCE::templates::catalog::v2::searchdescription_xml
                            : RESOURCE::templates::catalog::v3::searchdescription_xml;
    return ContentResponse::build(
        templateStr,
        kainjow::mustache::object({{"endpoint_root", endpoint_root}}),
        "application/opensearchdescription+xml"
    );
  } else if (url == "entry") {
    std::string entryId;
    try {
      entryId = request.get_url_part(3);
    } catch (const std::out_of_range&) {
      return UrlNotFoundResponse(request);
    }
    return handle_catalog_v_complete_entry(request, entryId);
  } else if (url == "entries") {
    return handle_catalog_v_entries(request, /*partial=*/false);
  } else if (url == "partial_entries") {
    return handle_catalog_v_entries(request, /*partial=*/true);
  } else if (url == "categories") {
    return handle_catalog_v_categories(request);
  } else if (url == "languages") {
    return handle_catalog_v_languages(request);
  } else if (url == "illustration") {
    return handle_catalog_v_illustration(request);
  } else {
    return UrlNotFoundResponse(request);
  }
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_root(const RequestContext& request)
{
  const std::string libraryId = getLibraryId();
  const std::string endpointVersion = request.get_url_part(1);
  return ContentResponse::build(
             RESOURCE::templates::catalog::root_xml,
             kainjow::mustache::object{
               {"date", gen_date_str()},
               {"endpoint_root", m_root + "/catalog/" + endpointVersion},
               {"feed_id", gen_uuid(libraryId)},
               {"all_entries_feed_id", gen_uuid(libraryId + "/entries")},
               {"partial_entries_feed_id", gen_uuid(libraryId + "/partial_entries")},
               {"category_list_feed_id", gen_uuid(libraryId + "/categories")},
               {"language_list_feed_id", gen_uuid(libraryId + "/languages")}
             },
             opdsMimeType[OPDS_NAVIGATION_FEED]
  );
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_entries(const RequestContext& request, bool partial)
{
  const std::string endpointVersion = request.get_url_part(1);
  kiwix::OPDSDumper opdsDumper = getOPDSDumper();
  const auto bookIds = search_catalog(request, opdsDumper);
  const auto opdsFeed = opdsDumper.dumpOPDSFeed(endpointVersion,
                                                bookIds,
                                                request.get_query(),
                                                partial);
  return ContentResponse::build(
             opdsFeed,
             opdsMimeType[OPDS_ACQUISITION_FEED]
  );
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_complete_entry(const RequestContext& request, const std::string& entryId)
{
  try {
    mp_library->getBookById(entryId);
  } catch (const std::out_of_range&) {
    return UrlNotFoundResponse(request);
  }

  const std::string endpointVersion = request.get_url_part(1);
  kiwix::OPDSDumper opdsDumper = getOPDSDumper();
  return ContentResponse::build(
             opdsDumper.dumpOPDSCompleteEntry(endpointVersion, entryId),
             opdsMimeType[OPDS_ENTRY]
  );
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_categories(const RequestContext& request)
{
  const std::string endpointVersion = request.get_url_part(1);
  kiwix::OPDSDumper opdsDumper = getOPDSDumper();
  return ContentResponse::build(
             opdsDumper.categoriesOPDSFeed(endpointVersion),
             opdsMimeType[OPDS_NAVIGATION_FEED]
  );
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_languages(const RequestContext& request)
{
  const std::string endpointVersion = request.get_url_part(1);
  kiwix::OPDSDumper opdsDumper = getOPDSDumper();
  return ContentResponse::build(
             opdsDumper.languagesOPDSFeed(endpointVersion),
             opdsMimeType[OPDS_NAVIGATION_FEED]
  );
}

std::unique_ptr<Response> InternalServer::handle_catalog_v_illustration(const RequestContext& request)
{
  try {
    const auto bookId  = request.get_url_part(3);
    auto book = mp_library->getBookByIdThreadSafe(bookId);

    unsigned int size;
    try {
      size = request.get_argument<unsigned int>("size");
    } catch (...) {
      return HTTP400Response(request);
    }

    auto illustration = book.getIllustration(size);
    return ContentResponse::build(
               illustration->getData(),
               illustration->getMimeType()
    );
  } catch(const std::out_of_range&) {
    return UrlNotFoundResponse(request);
  } catch(const std::runtime_error&) {
    return UrlNotFoundResponse(request);
  }
}

} // namespace kiwix
