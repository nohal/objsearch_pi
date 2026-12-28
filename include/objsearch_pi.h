/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Vector Chart Object Search Plugin
 * Author:   Pavel Kalian
 *
 ***************************************************************************
 *   Copyright (C) 2014 by Pavel Kalian                                    *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */

#ifndef _OBJSEARCHPI_H_
#define _OBJSEARCHPI_H_

#include <wx/wxprec.h>

#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <queue>
#include <string>
#include <vector>
#include <wx/fileconf.h>
#include <wx/progdlg.h>
#include <wx/timer.h>
// #include <wx/thread.h>
// #include <wx/event.h>
#include "config.h"

#define MY_API_VERSION_MAJOR 1
#define MY_API_VERSION_MINOR 16

#include "ocpn_plugin.h"
#include <cstdint> // ocpn_plugin.h uses uint64_t without including it

#include "ObjSearchDialog.h"
#ifdef __ANDROID__
#include "objsearchpages.h"
#include "webui.h"
#endif

// Define NAN, which is unavailable on Windows
#ifdef _MSC_VER
#define INFINITY (DBL_MAX + DBL_MAX)
#define NAN (INFINITY - INFINITY)
#endif

//----------------------------------------------------------------------------------------------------------
//    The PlugIn Class Definition
//----------------------------------------------------------------------------------------------------------

#define OBJSEARCH_TOOL_POSITION                                                \
    -1 // Request default positioning of toolbar tool

class objsearch_pi;

struct Chart {
    wxLongLong id;
    wxString name;
    double scale;
    int nativescale;
    Chart()
        : id(-1)
        , name(wxEmptyString)
        , scale(0.0)
        , nativescale(-1)
    {
    }
};

class DistanceMercatorFunc : public wxSQLite3::ScalarFunction {
public:
    DistanceMercatorFunc() { };
    void Execute(wxSQLite3::FunctionContext& ctx);
};

class DbThread : public wxThread {
public:
    DbThread(objsearch_pi* handler)
        : wxThread()
    {
        Create();
        m_pHandler = handler;
        m_bIsWriting = false;
    }
    ~DbThread();
    void* Entry();
    bool IsWriting() { return m_bIsWriting; }

protected:
    objsearch_pi* m_pHandler;

private:
    std::atomic<bool> m_bIsWriting;
};

class SettingsDialogImpl : public SettingsDialog {
public:
#ifdef __WXOSX__
    SettingsDialogImpl(objsearch_pi* plugin, wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxString& title = _("Object Search Settings"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxSize(600, 450),
        long style = wxCAPTION | wxCLOSE_BOX | wxMAXIMIZE_BOX | wxRESIZE_BORDER
            | wxSYSTEM_MENU | wxSTAY_ON_TOP);
#else
    SettingsDialogImpl(objsearch_pi* plugin, wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxString& title = _("Object Search Settings"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxSize(600, 450),
        long style = wxCAPTION | wxCLOSE_BOX | wxMAXIMIZE_BOX | wxRESIZE_BORDER
            | wxSYSTEM_MENU);
#endif
    ~SettingsDialogImpl();
    void OnBrowse(wxCommandEvent& event);
    void OnOk(wxCommandEvent& event);
    void OnCancel(wxCommandEvent& event);

private:
    objsearch_pi* p_plugin;
};

class ObjSearchDialogImpl : public ObjSearchDialog {
public:
#ifdef __WXOSX__
    ObjSearchDialogImpl(objsearch_pi* plugin, wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxString& title = _("Chart Object Search"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxSize(660, 450),
        long style = wxCAPTION | wxCLOSE_BOX | wxMAXIMIZE_BOX | wxRESIZE_BORDER
            | wxSYSTEM_MENU | wxSTAY_ON_TOP);
#else
    ObjSearchDialogImpl(objsearch_pi* plugin, wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxString& title = _("Chart Object Search"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxSize(660, 450),
        long style = wxCAPTION | wxCLOSE_BOX | wxMAXIMIZE_BOX | wxRESIZE_BORDER
            | wxSYSTEM_MENU);
#endif
    ~ObjSearchDialogImpl();

    void ClearFeatures();
    void AddFeature(const wxString& feature);

    void ClearObjects();
    void AddObject(const wxString& feature, const wxString& objectname,
        double lat, double lon, double dist, double scale, int nativescale,
        const wxString& chart);

    void SortResults();

    /// Get the description of a feature for the user
    ///
    /// \param feature_name Feature name used by the charts
    static wxString HumanizeFeatureName(const wxString& feature_name);

protected:
    CheckListComboPopup* m_clcPopup;
    void OnSearch(wxCommandEvent& event);
    void OnItemSelected(wxListEvent& event);
    void OnClose(wxCommandEvent& event);
    void OnShowOnChart(wxCommandEvent& event);
    void OnLeftDClick(wxMouseEvent& event);
    void OnSettings(wxCommandEvent& event);
    void ObjSearchDialogOnCharHook(wxKeyEvent& event)
    {
        if (event.GetKeyCode() == WXK_ESCAPE) {
            Hide();
        }
        event.Skip();
    }
    void ObjSearchDialogOnShow(wxShowEvent& event)
    {
        m_textCtrlSearchTerm->SetFocus();
        event.Skip();
    }

private:
    void SaveSettings();
    /// Remember the widths of the result columns, the user may have changed
    /// them
    void StoreColumnWidths();
    std::vector<int> m_column_widths;
    objsearch_pi* p_plugin;
};

class objsearch_pi : public opencpn_plugin_116 {
public:
    objsearch_pi(void* ppimgr);
    ~objsearch_pi();

    //    The required PlugIn Methods
    int Init();
    bool DeInit();

    int GetAPIVersionMajor();
    int GetAPIVersionMinor();
    int GetPlugInVersionMajor();
    int GetPlugInVersionMinor();
    wxBitmap* GetPlugInBitmap();
    wxString GetCommonName();
    wxString GetShortDescription();
    wxString GetLongDescription();

    //    The override PlugIn Methods
    void SetCurrentViewPort(PlugIn_ViewPort& vp);
    int GetToolbarToolCount();
    void OnToolbarToolCallback(int id);
    void SetPositionFix(PlugIn_Position_Fix& pfix);
    void SendVectorChartObjectInfo(wxString& chart, wxString& feature,
        wxString& objname, double lat, double lon, double scale,
        int nativescale);
    void ShowPreferencesDialog(wxWindow* parent);

    // Other public methods
    wxString GetDataDir()
    {
        return GetPluginDataDir("objsearch_pi") + wxFileName::GetPathSeparator()
            + "data" + wxFileName::GetPathSeparator();
    }
    void SetColorScheme(PI_ColorScheme cs);

    void FindObjects(const wxString& feature_filter,
        const wxString& search_string, double lat, double lon, double dist);

    bool GetAutoClose() { return m_bCloseOnShow; }
    int GetRangeLimit() { return m_iLimitRange; }
    void SetAutoClose(bool val) { m_bCloseOnShow = val; }
    void SetRangeLimit(int val)
    {
        m_iLimitRange = floor(fromUsrDistance_Plugin(val) + 0.5);
    }
    /// Size of the search dialog to restore, wxDefaultSize if not known
    wxSize GetDialogSize() { return m_dialog_size; }
    void SetDialogSize(const wxSize& size) { m_dialog_size = size; }
    /// Widths of the result columns separated by commas, empty if not known
    wxString GetColumnWidths() { return m_column_widths; }
    void SetColumnWidths(const wxString& widths) { m_column_widths = widths; }

    double GetLat()
    {
        if (std::isnan(m_boatlat) || std::isnan(m_boatlon))
            return m_vplat;
        else
            return m_boatlat;
    }
    double GetLon()
    {
        if (std::isnan(m_boatlat) || std::isnan(m_boatlon))
            return m_vplon;
        else
            return m_boatlon;
    }

    void SetDBThreadRunning(bool state) { m_db_thread_running = state; }
    bool IsDBThreadRunning() { return m_db_thread_running; }

    /// Scan the charts in an area for objects
    ///
    /// \param lat1 Latitude of one corner of the area
    /// \param lon1 Longitude of one corner of the area
    /// \param lat2 Latitude of the opposite corner
    /// \param lon2 Longitude of the opposite corner
    /// \param scales Chart scales to scan at
    void ScanCharts(
        int lat1, int lon1, int lat2, int lon2, const std::vector<int>& scales);
    void StopScan() { finishing = true; };

    /// Import objects from a CSV file, see README.md for the format
    ///
    /// \param path The file
    /// \param parent Parent window of the progress dialog
    void ImportCSV(const wxString& path, wxWindow* parent);

protected:
    int QueryDB(const wxString& sql) { return QueryDB(m_db, sql); }
    /// Take the next query waiting to be executed by the DB thread
    ///
    /// \param query Receives the query
    /// \return false if there is none
    bool GetQuery(wxString& query);

private:
    void ScanArea(int latmin, int lonmin, int latmax, int lonmax, int scale);
    void CreateObject(double lat, double lon, wxString& name, wxString& feature,
        wxString& source, long scale, double truescale);
    static int ProcessCsvLine(void* plugin, int cnt, const char** cv);

    /// Shown while importing
    wxProgressDialog* m_prgdlg;
    int m_iProcessed;

#ifdef __ANDROID__
    /// Do something after the page is closed. Replaces what was to be done
    /// before.
    ///
    /// \param action What to do
    void RunAfterPage(std::function<void()> action);

    /// Do what was requested on the configuration page
    ///
    /// \param values The values saved
    void RunSettingsRequest(const std::string& values);

    /// Show the touch friendly search page
    ///
    /// \return false if not possible
    bool OpenSearchPage();

    /// Touch friendly search or configuration page
    webui::Page m_page;
    /// The last search
    objsearch_pages::SearchRequest m_search;
    /// What to do after the page is closed, empty if nothing
    std::function<void()> m_after_page;
    /// Waits for the page to be closed
    wxTimer m_page_timer;
#endif

    bool LoadConfig();
    bool SaveConfig();
    std::atomic<bool> m_db_thread_running;

    bool m_bCloseOnShow;
    int m_iLimitRange;
    wxSize m_dialog_size;
    wxString m_column_widths;

    wxFileConfig* m_pconfig;
    wxWindow* m_parent_window;

    int m_display_width, m_display_height;
    int m_leftclick_tool_id;

    ObjSearchDialogImpl* m_pObjSearchDialog;

    std::map<wxString, Chart> m_chartsInDb;
    std::map<wxString, int> m_featuresInDb;
    wxSQLite3::Database* m_db;

    long GetChartId(wxString chart);
    int GetFeatureId(wxString feature);

    Chart StoreNewChart(wxString chart, double scale, int nativescale);
    wxLongLong StoreNewFeature(wxString feature);
    void StoreNewObject(long chart_id, long feature_id, wxString objname,
        double lat, double lon);

    wxString m_chartLoading;
    std::atomic<bool> m_bDBUsable;

    wxSQLite3::Database* initDB();
    void clearDB(wxSQLite3::Database* db);

    int QueryDB(wxSQLite3::Database* db, const wxString& sql);
    wxSQLite3::ResultSet SelectFromDB(
        wxSQLite3::Database* db, const wxString& sql);

    double m_boatlat;
    double m_boatlon;

    double m_vplat;
    double m_vplon;

    double m_vpppm;
    double m_vpscale;
    double vplat_min, vplat_max, vplon_min, vplon_max;
    bool finishing;

    DbThread* m_pThread;
    wxCriticalSection m_pThreadCS; // protects the m_pThread pointer
    friend class DbThread; // allow it to access our m_pThread

    std::queue<wxString> query_queue;
    wxCriticalSection m_queueCS; // protects query_queue
    // Held while writing to the database, so that the DB thread can't insert
    // anything before the ID of a new row is read
    wxCriticalSection m_dbCS;

    DistanceMercatorFunc distMercFunc;

    double CalculatePPM(float scale);
    wxBitmap m_logo;
    bool m_shown;
};

#endif
