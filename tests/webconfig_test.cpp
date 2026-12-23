/******************************************************************************
 * Copyright (C) 2026 Pavel Kalian
 * SPDX-License-Identifier: GPL-2.0-or-later
 ******************************************************************************/

// Self check of the configuration page, built with -DWITH_TESTS=ON

#undef NDEBUG
#include <cassert>
#include <memory>

#include <json/json.h>

#include "objsearchwebconfig.h"

using namespace objsearch_webconfig;

static Json::Value Parse(const std::string& s)
{
    Json::Value v;
    const std::unique_ptr<Json::CharReader> reader(
        Json::CharReaderBuilder().newCharReader());
    assert(reader->parse(s.data(), s.data() + s.size(), &v, nullptr));
    return v;
}

int main()
{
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
