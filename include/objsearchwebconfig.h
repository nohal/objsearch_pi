/******************************************************************************
 * Copyright (C) 2026 Pavel Kalian
 * SPDX-License-Identifier: GPL-2.0-or-later
 ******************************************************************************/

#ifndef _OBJSEARCHWEBCONFIG_H_
#define _OBJSEARCHWEBCONFIG_H_

#include <string>
#include <vector>

#include <wx/arrstr.h>
#include <wx/string.h>
#include <wx/wxsqlite3.h>

/// Touch friendly search and configuration pages used on Android, see
/// opencpn-libs/webconfig/README.md
namespace objsearch_webconfig {

/// What the user asked for on the page
struct Request {
    /// Scan the charts
    bool scan = false;
    /// Corners of the area to scan in degrees
    int from_lat = 0;
    int from_lon = 0;
    int to_lat = 0;
    int to_lon = 0;
    /// Chart scales to scan at
    std::vector<int> scales;
    /// CSV file to import, empty if none
    wxString import_file;
};

/// Describe the page
///
/// \param area Request with the area to preset
/// \param csv_files Full paths of the files offered for import
/// \param csv_dir Directory the user can put the files to
/// \return JSON text with the form
std::string BuildForm(const Request& area, const wxArrayString& csv_files,
    const wxString& csv_dir);

/// Read the values saved on the page
///
/// \param values JSON text with the values
/// \param request Receives the request
/// \return false if the values are not valid
bool ParseValues(const std::string& values, Request& request);

/// What the user entered or asked for on the search page
struct SearchRequest {
    /// Part of the object name to search for
    std::string text;
    /// Names of the features to search for, empty for all
    std::vector<std::string> types;
    /// Maximum distance in nautical miles, 0 if unlimited
    int range = 0;
    /// Show a position on the chart
    bool show = false;
    /// Position to show and its scale in pixels per meter
    double lat = 0;
    double lon = 0;
    double scale = 0;
    /// Open the settings
    bool settings = false;
};

/// Feature type to choose from
struct FeatureType {
    /// Feature name in the database
    wxString name;
    /// Description for the user
    wxString label;
};

/// Controls of the search page
extern const char* const kSearchJs;

/// Describe the search page
///
/// \param search Text, types and range to preset
/// \param types Feature types in the database
/// \param unit Unit of distance used by the user
/// \param per_mile Length of a nautical mile in the unit
/// \return JSON text with the form
std::string BuildSearchForm(const SearchRequest& search,
    const std::vector<FeatureType>& types, const wxString& unit,
    double per_mile);

/// Read the values saved on the search page or sent as a query by it
///
/// \param values JSON text with the values
/// \param search Receives the values
/// \return false if they are not valid
bool ParseSearch(const std::string& values, SearchRequest& search);

/// Find objects, the nearest first. Never throws.
///
/// \param db The database, with the distanceMercator function
/// \param query Values of the search page, JSON text
/// \param lat Latitude to measure the distance from
/// \param lon Longitude to measure the distance from
/// \return JSON text with the total number of objects found and the nearest of
/// them, or an error
std::string FindObjects(
    wxSQLite3::Database& db, const std::string& query, double lat, double lon);

} // namespace objsearch_webconfig

#endif // _OBJSEARCHWEBCONFIG_H_
