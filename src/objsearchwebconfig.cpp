/******************************************************************************
 * Copyright (C) 2026 Pavel Kalian
 * SPDX-License-Identifier: GPL-2.0-or-later
 ******************************************************************************/

#include "objsearchwebconfig.h"

#include <cmath>
#include <memory>

#include <json/json.h>
#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/log.h>

namespace objsearch_webconfig {

namespace {

    /// Scales offered, the same as in the desktop dialog, with their defaults
    const struct {
        int scale;
        bool enabled;
    } kScales[] = { { 5000000, true }, { 1000000, true }, { 200000, false } };

    /// Most objects sent to the search page
    constexpr int kMaxResults = 200;

    std::string Utf8(const wxString& s) { return s.ToUTF8().data(); }

    std::string Write(const Json::Value& v)
    {
        return Json::writeString(Json::StreamWriterBuilder(), v);
    }

    /// Read a JSON object
    ///
    /// \param text The JSON text
    /// \param v Receives the object
    /// \return false if it is not one
    bool ReadObject(const std::string& text, Json::Value& v)
    {
        const std::unique_ptr<Json::CharReader> reader(
            Json::CharReaderBuilder().newCharReader());
        return reader->parse(
                   text.data(), text.data() + text.size(), &v, nullptr)
            && v.isObject();
    }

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
    return Write(form);
}

bool ParseValues(const std::string& values, Request& request)
{
    Json::Value v;
    if (!ReadObject(values, v)) {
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

const char* const kSearchJs = R"js('use strict';
(() => {
  const W = webconfig;
  const el = W.el;
  const t = (s) => W.data.strings[s];
  let input, results, run = 0;

  const show = (item, o) => {
    item.show = { lat: o.lat, lon: o.lon, scale: o.scale };
    W.close();
  };
  const message = (s) => results.replaceChildren(el('p', { className: 'dim' }, s));
  const search = async (item, scroll) => {
    const mine = ++run;
    if (!item.text) return message(t('empty'));
    message(t('searching'));
    let r;
    try { r = await W.query(item); } catch (e) { r = { error: true }; }
    if (mine !== run) return; // Another search was started
    if (r.error) return message(t('error'));
    if (!r.objects.length) return message(t('none'));
    const { unit, per_mile: perMile, types } = W.data;
    results.replaceChildren(
      r.total > r.objects.length ? el('p', { className: 'dim' },
        t('more').replace('%1', r.objects.length).replace('%2', r.total)) : '',
      ...r.objects.map((o) => el('div', { className: 'item' },
        el('button', { className: 'open', onclick: () => show(item, o) },
          el('div', {}, o.name, el('div', { className: 'dim' },
            `${types[o.type] || o.type} · ${(o.distance * perMile).toFixed(1)} ${unit}`))))));
    if (scroll) results.scrollIntoView();
  };

  W.types.search = (f, item, change) => {
    input = el('input', { type: 'search', value: item.text, enterKeyHint: 'search',
      'aria-label': t('search'), autocapitalize: 'off', spellcheck: false,
      oninput: () => change(input.value) });
    return el('form', { style: 'display: flex; flex: 1; gap: 8px; min-width: 0',
      onsubmit: (e) => { e.preventDefault(); input.blur(); search(item, true); } },
      input, el('button', { className: 'primary' }, t('search')));
  };
  W.types.featureTypes = (f, item, change) => {
    const label = () => item.types.map((n) => W.data.types[n] || n).join(', ') || t('all');
    const b = el('button', { className: 'open', style: 'border: 1px solid var(--line)',
      onclick: () => {
        const boxes = Object.entries(W.data.types).sort((a, c) => a[1].localeCompare(c[1]))
          .map(([name, text]) => {
            const box = el('input', { type: 'checkbox', checked: item.types.includes(name),
              onchange: () => {
                change(item.types.filter((n) => n !== name).concat(box.checked ? [name] : []));
                b.textContent = label();
              } });
            return el('label', { className: 'row bool' }, el('span', { className: 'label' }, text), box);
          });
        W.dialog(f.label, el('div', { style: 'max-height: 60vh; overflow: auto' }, boxes), [
          [t('all'), '', () => { change([]); b.textContent = label(); }],
          [t('done'), 'primary']]);
      } }, label());
    return b;
  };
  W.types.settings = (f, item) => el('button', { className: 'wide', style: 'margin: 0',
    onclick: () => { item.settings = true; W.close(); } }, t('settings'));
  W.types.results = (f, item) => {
    results = el('div', { style: 'flex: 1; min-width: 0; scroll-margin-top: 70px',
      role: 'region', 'aria-live': 'polite' });
    // The last search, also when the page gets reloaded after a rotation
    search(item, false);
    return results;
  };
})();
)js";

std::string BuildSearchForm(const SearchRequest& search,
    const std::vector<FeatureType>& types, const wxString& unit,
    double per_mile)
{
    Json::Value form;
    form["title"] = Utf8(_("Object Search"));
    form["autosave"] = true;
    form["values"]["text"] = search.text;
    form["values"]["types"] = Json::arrayValue;
    for (const auto& name : search.types) {
        form["values"]["types"].append(name);
    }
    form["values"]["range"] = search.range;

    const auto add
        = [&form](const char* key, const char* type) -> Json::Value& {
        Json::Value field;
        field["key"] = key;
        field["type"] = type;
        return form["fields"].append(field);
    };
    add("text", "search");
    add("types", "featureTypes")["label"] = Utf8(_("Type"));
    Json::Value& range = add("range", "number");
    range["label"] = Utf8(_("Limit range to") + " (" + _("NMi") + ", "
        + _("0 = Unlimited") + ")");
    range["min"] = 0;
    range["max"] = 10000;
    add("settings", "settings");
    add("results", "results");

    Json::Value& data = form["data"];
    data["types"] = Json::objectValue;
    for (const auto& type : types) {
        data["types"][Utf8(type.name)] = Utf8(type.label);
    }
    data["unit"] = Utf8(unit);
    data["per_mile"] = per_mile;
    Json::Value& strings = data["strings"];
    strings["search"] = Utf8(_("Search"));
    strings["settings"] = Utf8(_("Settings..."));
    strings["all"] = Utf8(_("All"));
    strings["done"] = Utf8(_("Done"));
    strings["empty"] = Utf8(_("Enter a part of the name of the object."));
    strings["searching"] = Utf8(_("Searching..."));
    strings["none"] = Utf8(
        _("Nothing found. Only objects from charts you have already displayed, "
          "scanned or imported can be found, see the settings."));
    strings["more"] = Utf8(_("The nearest %1 of %2 objects found:"));
    strings["error"]
        = Utf8(_("There is a problem with your database, check the "
                 "OpenCPN logfile for more information."));
    return Write(form);
}

bool ParseSearch(const std::string& values, SearchRequest& search)
{
    Json::Value v;
    if (!ReadObject(values, v) || !v["text"].isString() || !v["types"].isArray()
        || !v["range"].isInt() || v["range"].asInt() < 0) {
        return false;
    }
    SearchRequest s;
    s.text = v["text"].asString();
    for (const auto& type : v["types"]) {
        if (!type.isString()) {
            return false;
        }
        s.types.push_back(type.asString());
    }
    s.range = v["range"].asInt();
    const Json::Value& show = v["show"];
    if (show.isObject()) {
        if (!show["lat"].isNumeric() || !show["lon"].isNumeric()
            || !show["scale"].isNumeric()) {
            return false;
        }
        s.lat = show["lat"].asDouble();
        s.lon = show["lon"].asDouble();
        s.scale = show["scale"].asDouble();
        s.show = std::abs(s.lat) <= 90 && std::abs(s.lon) <= 180;
    }
    s.settings = v["settings"].isBool() && v["settings"].asBool();
    search = s;
    return true;
}

std::string FindObjects(
    wxSQLite3::Database& db, const std::string& query, double lat, double lon)
{
    Json::Value reply;
    SearchRequest search;
    if (!ParseSearch(query, search)) {
        reply["error"] = "Invalid query";
        return Write(reply);
    }
    reply["total"] = 0;
    reply["objects"] = Json::arrayValue;
    wxString sql
        = "SELECT f.featurename, o.objname, o.lat, o.lon, ch.scale, "
          "distanceMercator(o.lat, o.lon, ?, ?) AS distance, COUNT(*) OVER () "
          "FROM object o LEFT JOIN feature f ON (o.feature_id = f.id) "
          "LEFT JOIN chart ch ON (o.chart_id = ch.id) "
          "WHERE o.objname LIKE ?";
    if (!search.types.empty()) {
        sql += " AND f.featurename IN (?";
        for (size_t i = 1; i < search.types.size(); ++i) {
            sql += ", ?";
        }
        sql += ")";
    }
    if (search.range > 0) {
        sql += " AND distance <= ?";
    }
    sql += wxString::Format(" ORDER BY distance LIMIT %d", kMaxResults);
    try {
        wxSQLite3::Statement statement = db.PrepareStatement(sql);
        int i = 0;
        statement.Bind(++i, lat);
        statement.Bind(++i, lon);
        statement.Bind(
            ++i, "%" + wxString::FromUTF8(search.text.c_str()) + "%");
        for (const auto& type : search.types) {
            statement.Bind(++i, wxString::FromUTF8(type.c_str()));
        }
        if (search.range > 0) {
            statement.Bind(++i, search.range);
        }
        wxSQLite3::ResultSet set = statement.ExecuteQuery();
        while (set.NextRow()) {
            Json::Value object;
            object["type"] = Utf8(set.GetAsString(0));
            object["name"] = Utf8(set.GetAsString(1));
            object["lat"] = set.GetDouble(2);
            object["lon"] = set.GetDouble(3);
            object["scale"] = set.GetDouble(4);
            object["distance"] = set.GetDouble(5);
            reply["total"] = set.GetInt(6);
            reply["objects"].append(object);
        }
    } catch (wxSQLite3::Exception& e) {
        wxLogMessage("OBJSEARCH_PI: DB Exception: %i : %s", e.GetErrorCode(),
            e.GetMessage());
        reply["error"] = Utf8(e.GetMessage());
    }
    return Write(reply);
}

} // namespace objsearch_webconfig
