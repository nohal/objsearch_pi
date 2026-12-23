/******************************************************************************
 * Copyright (C) 2026 Pavel Kalian
 * SPDX-License-Identifier: GPL-2.0-or-later
 ******************************************************************************/

// Self check of the configuration page, built with -DWITH_TESTS=ON

#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>

#include <json/json.h>

#include "objsearchwebconfig.h"
#include "webconfig.h"

using namespace objsearch_webconfig;

static Json::Value Parse(const std::string& s)
{
    Json::Value v;
    const std::unique_ptr<Json::CharReader> reader(
        Json::CharReaderBuilder().newCharReader());
    assert(reader->parse(s.data(), s.data() + s.size(), &v, nullptr));
    return v;
}

/// Replacement of the function of the plugin, needs OpenCPN there
class Distance : public wxSQLite3::ScalarFunction {
    void Execute(wxSQLite3::FunctionContext& ctx) override
    {
        ctx.SetResult(60
            * std::hypot(ctx.GetDouble(0) - ctx.GetDouble(2),
                ctx.GetDouble(1) - ctx.GetDouble(3)));
    }
};

static std::string Values(const SearchRequest& s)
{
    return Parse(BuildSearchForm(s, {}, "km", 1.852))["values"]
        .toStyledString();
}

static void TestSearch(wxSQLite3::Database& db)
{
    const auto find = [&db](const SearchRequest& s) {
        return Parse(FindObjects(db, Values(s), 10, 20));
    };
    SearchRequest s;
    s.text = "buoy";
    Json::Value r = find(s);
    assert(r["total"] == 302 && r["objects"].size() == 200);
    assert(r["objects"][0]["name"] == "Buoy 0");
    assert(r["objects"][0]["type"] == "BOYLAT");
    assert(r["objects"][0]["scale"].asDouble() == 0.5);

    // Quotes are a part of the name, an object may lack its chart
    s.text = "d'Or";
    r = find(s);
    assert(r["total"] == 1);
    assert(r["objects"][0]["name"]
        == wxString::FromUTF8("Rocher d'Or é").ToUTF8().data());
    assert(r["objects"][0]["scale"].asDouble() == 0);

    s.text = "buoy";
    s.types = { "UWTROC", "BOYCAR" };
    assert(find(s)["total"] == 2);
    s.types.clear();
    s.range = 6; // 0.1 degree, 0.001 between the buoys
    r = find(s);
    assert(r["total"].asInt() >= 99 && r["total"].asInt() <= 101);
    s.text = "nothing";
    r = find(s);
    assert(r["total"] == 0 && r["objects"].isArray() && !r.isMember("error"));

    assert(Parse(FindObjects(db, "[]", 0, 0)).isMember("error"));
    wxSQLite3::Database empty;
    empty.Open(":memory:");
    assert(Parse(FindObjects(empty, Values(s), 0, 0)).isMember("error"));

    // What is asked for on closing the page
    Json::Value v = Parse(Values(s));
    SearchRequest out;
    assert(ParseSearch(v.toStyledString(), out));
    assert(!out.show && !out.settings && out.range == 6);
    v["show"]["lat"] = -24;
    v["show"]["lon"] = 1.5;
    v["show"]["scale"] = 0;
    assert(ParseSearch(v.toStyledString(), out));
    assert(out.show && out.lat == -24 && out.lon == 1.5);
    v["show"]["lat"] = 91;
    assert(ParseSearch(v.toStyledString(), out) && !out.show);
    v["show"]["lat"] = "x";
    assert(!ParseSearch(v.toStyledString(), out));
}

int main(int argc, char** argv)
{
    Distance distance;
    wxSQLite3::Database db;
    db.Open(":memory:");
    db.CreateFunction("distanceMercator", 4, distance);
    db.ExecuteUpdate("CREATE TABLE chart (id INTEGER PRIMARY KEY, scale REAL)");
    db.ExecuteUpdate(
        "CREATE TABLE feature (id INTEGER PRIMARY KEY, featurename TEXT)");
    db.ExecuteUpdate("CREATE TABLE object (chart_id INTEGER, feature_id "
                     "INTEGER, objname TEXT, lat REAL, lon REAL)");
    db.ExecuteUpdate("INSERT INTO chart VALUES (1, 0.5)");
    db.ExecuteUpdate("INSERT INTO feature VALUES (1, 'BOYLAT'), (2, 'UWTROC'), "
                     "(3, 'BOYCAR')");
    db.ExecuteUpdate(
        "WITH RECURSIVE n(i) AS (SELECT 299 UNION ALL SELECT i - 1 "
        "FROM n WHERE i > 0) INSERT INTO object SELECT 1, 1, "
        "'Buoy ' || i, 10 + i / 1000.0, 20 FROM n");
    db.ExecuteUpdate(wxString::FromUTF8(
        "INSERT INTO object VALUES (0, 2, 'Rocher d''Or é', 10, 21), "
        "(1, 2, 'Buoy rock', 11, 20), (1, 3, 'BUOY north', 12, 20)"));
    TestSearch(db);

    // webconfig_test serve: show the search page in a desktop browser
    if (argc > 1) {
        SearchRequest s;
        webconfig::WebConfig page;
        const std::string url = page.Start(
            BuildSearchForm(s,
                { { "BOYLAT", "Buoy, lateral" }, { "BOYCAR", "Buoy, cardinal" },
                    { "UWTROC", "Underwater rock / awash rock" } },
                "km", 1.852),
            kSearchJs, [](const std::string&) { },
            [&db](const std::string& q) { return FindObjects(db, q, 10, 20); });
        puts(url.c_str());
        fflush(stdout);
        getchar();
        return 0;
    }

    Request area;
    area.from_lat = -80;
    area.from_lon = -46;
    area.to_lat = -23;
    area.to_lon = -45;
    wxArrayString files;

    // Without files to import, all fields have a value
    Json::Value form = Parse(BuildForm(area, files, "/data"));
    for (const auto& field : form["fields"]) {
        assert(form["values"].isMember(field["key"].asString()));
    }
    assert(!form["values"].isMember("import"));

    files.Add("/data/a b.csv");
    form = Parse(BuildForm(area, files, "/data"));
    Json::Value values = form["values"];

    // Saving without a request must do nothing
    Request r;
    assert(ParseValues(values.toStyledString(), r));
    assert(!r.scan && r.import_file.IsEmpty());
    assert(r.from_lat == -80 && r.from_lon == -46);
    assert(r.to_lat == -23 && r.to_lon == -45);
    assert((r.scales == std::vector<int> { 5000000, 1000000 }));

    values["scan"] = true;
    values["scale_5000000"] = false;
    values["scale_200000"] = true;
    values["import"] = "/data/a b.csv";
    assert(ParseValues(values.toStyledString(), r));
    assert(r.scan && r.import_file == "/data/a b.csv");
    assert((r.scales == std::vector<int> { 1000000, 200000 }));

    // Invalid input leaves the request alone
    values["to_lat"] = 81;
    assert(!ParseValues(values.toStyledString(), r));
    values["to_lat"] = "x";
    assert(!ParseValues(values.toStyledString(), r));
    assert(!ParseValues("[]", r) && !ParseValues("{", r));
    assert(r.scan && r.to_lat == -23);
    return 0;
}
