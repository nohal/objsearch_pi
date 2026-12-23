/******************************************************************************
 * Copyright (C) 2026 Pavel Kalian
 * SPDX-License-Identifier: GPL-2.0-or-later
 ******************************************************************************/

#include "objsearchwebconfig.h"

#include <memory>

#include <json/json.h>
#include <wx/filename.h>
#include <wx/intl.h>

namespace objsearch_webconfig {

namespace {

    /// Scales offered, the same as in the desktop dialog, with their defaults
    const struct {
        int scale;
        bool enabled;
    } kScales[] = { { 5000000, true }, { 1000000, true }, { 200000, false } };

    std::string Utf8(const wxString& s) { return s.ToUTF8().data(); }

}

std::string BuildForm(const Request& area, const wxArrayString& csv_files,
    const wxString& csv_dir)
{
    Json::Value form;
    form["title"] = Utf8(_("Object Search Settings"));
    const auto add
        = [&form](const std::string& key, const wxString& label,
              const char* type, const Json::Value& value) -> Json::Value& {
        Json::Value field;
        field["key"] = key;
        field["label"] = Utf8(label);
        field["type"] = type;
        form["values"][key] = value;
        return form["fields"].append(field);
    };
    const auto degrees
        = [&add](const char* key, const wxString& label, int value, int limit) {
              Json::Value& field = add(key, label, "number", value);
              field["min"] = -limit;
              field["max"] = limit;
          };

    add("scan", _("Scan charts after closing this page"), "bool", false);
    add("scan_help", _("Area"), "info",
        Utf8(_("0-80S/N, 0-180E/W, W longitudes and S latitudes are expressed "
               "as negative numbers.\nThe area selected can't cross the 180th "
               "meridian")));
    degrees("from_lat", _("From latitude"), area.from_lat, 80);
    degrees("from_lon", _("From longitude"), area.from_lon, 180);
    degrees("to_lat", _("To latitude"), area.to_lat, 80);
    degrees("to_lon", _("To longitude"), area.to_lon, 180);
    for (const auto& s : kScales) {
        add("scale_" + std::to_string(s.scale),
            wxString::Format(_("Scale 1:%d"), s.scale), "bool", s.enabled);
    }

    if (csv_files.IsEmpty()) {
        add("import_help", _("Import data"), "info",
            Utf8(wxString::Format(
                _("Put a CSV file to %s to import it."), csv_dir)));
    } else {
        Json::Value& field = add("import", _("Import data"), "choice", "");
        Json::Value option;
        option["value"] = "";
        option["label"] = Utf8(_("None"));
        field["options"].append(option);
        for (const auto& path : csv_files) {
            option["value"] = Utf8(path);
            option["label"] = Utf8(wxFileName(path).GetFullName());
            field["options"].append(option);
        }
    }
    return Json::writeString(Json::StreamWriterBuilder(), form);
}

bool ParseValues(const std::string& values, Request& request)
{
    Json::Value v;
    const std::unique_ptr<Json::CharReader> reader(
        Json::CharReaderBuilder().newCharReader());
    if (!reader->parse(
            values.data(), values.data() + values.size(), &v, nullptr)
        || !v.isObject()) {
        return false;
    }
    const auto degrees = [&v](const char* key, int limit, int& value) {
        if (!v[key].isInt() || abs(v[key].asInt()) > limit) {
            return false;
        }
        value = v[key].asInt();
        return true;
    };
    Request r;
    if (!degrees("from_lat", 80, r.from_lat)
        || !degrees("from_lon", 180, r.from_lon)
        || !degrees("to_lat", 80, r.to_lat)
        || !degrees("to_lon", 180, r.to_lon)) {
        return false;
    }
    r.scan = v["scan"].isBool() && v["scan"].asBool();
    for (const auto& s : kScales) {
        const Json::Value& enabled = v["scale_" + std::to_string(s.scale)];
        if (enabled.isBool() && enabled.asBool()) {
            r.scales.push_back(s.scale);
        }
    }
    if (v["import"].isString()) {
        r.import_file = wxString::FromUTF8(v["import"].asString().c_str());
    }
    request = r;
    return true;
}

} // namespace objsearch_webconfig
