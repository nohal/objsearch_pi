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

/// Touch friendly configuration page used on Android, see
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

} // namespace objsearch_webconfig

#endif // _OBJSEARCHWEBCONFIG_H_
