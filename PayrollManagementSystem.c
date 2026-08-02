#define _WIN32_WINNT 0x0601
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "payroll.h"
#include "resource.h"

#define APP_CLASS_NAME "PayrollManagementSystemWindow"
#define APP_TITLE "Payroll Record Management System"
#define DEFAULT_DATA_FILE "payroll.dat"

static PayrollDatabase g_database;
static HWND g_mainWindow;
static HWND g_editId;
static HWND g_editName;
static HWND g_editPosition;
static HWND g_editSalary;
static HWND g_editHours;
static HWND g_editSearch;
static HWND g_listRecords;
static HWND g_statusBar;
static HWND g_recordsGroup;
static HWND g_btnAdd;
static HWND g_btnUpdate;
static HWND g_btnDelete;
static HWND g_btnClear;
static HWND g_btnSearch;
static HWND g_btnShowAll;
static HWND g_btnSave;
static HWND g_btnLoad;
static HFONT g_fontNormal;
static HFONT g_fontTitle;
static HBRUSH g_backgroundBrush;
static char g_currentFile[MAX_PATH] = DEFAULT_DATA_FILE;
static int g_selectedEmployeeId = -1;
static int g_isDirty = 0;

static void set_status(const char *message) {
    SendMessageA(g_statusBar, SB_SETTEXTA, 0, (LPARAM)message);
}

static void set_status_count(const char *message) {
    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s   |   %lu record%s",
             message,
             (unsigned long)g_database.count,
             g_database.count == 1U ? "" : "s");
    set_status(buffer);
}

static void show_error(HWND owner, const char *title, const char *message) {
    MessageBoxA(owner, message, title, MB_OK | MB_ICONERROR);
}

static void show_result_error(HWND owner, const char *title, PayrollResult result) {
    show_error(owner, title, payroll_result_message(result));
}

static void apply_font(HWND control, HFONT font) {
    SendMessage(control, WM_SETFONT, (WPARAM)font, TRUE);
}

static void trim_in_place(char *text) {
    char *start;
    char *end;

    if (text == NULL || text[0] == '\0') {
        return;
    }

    start = text;
    while (*start != '\0' && isspace((unsigned char)*start)) {
        ++start;
    }

    if (start != text) {
        memmove(text, start, strlen(start) + 1U);
    }

    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        --end;
    }
    *end = '\0';
}

static int parse_positive_integer(const char *text, int *value) {
    char *end;
    long parsed;

    if (text == NULL || value == NULL) {
        return 0;
    }

    errno = 0;
    parsed = strtol(text, &end, 10);
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }

    if (errno == ERANGE || end == text || *end != '\0' || parsed <= 0 || parsed > INT_MAX) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

static int parse_nonnegative_double(const char *text, double maximum, double *value) {
    char *end;
    double parsed;

    if (text == NULL || value == NULL) {
        return 0;
    }

    errno = 0;
    parsed = strtod(text, &end);
    while (*end != '\0' && isspace((unsigned char)*end)) {
        ++end;
    }

    if (errno == ERANGE || end == text || *end != '\0' || parsed < 0.0 || parsed > maximum) {
        return 0;
    }

    *value = parsed;
    return 1;
}

static int get_record_from_form(PayrollRecord *record) {
    char idText[32];
    char salaryText[64];
    char hoursText[64];

    if (record == NULL) {
        return 0;
    }

    memset(record, 0, sizeof(*record));
    GetWindowTextA(g_editId, idText, sizeof(idText));
    GetWindowTextA(g_editName, record->name, sizeof(record->name));
    GetWindowTextA(g_editPosition, record->position, sizeof(record->position));
    GetWindowTextA(g_editSalary, salaryText, sizeof(salaryText));
    GetWindowTextA(g_editHours, hoursText, sizeof(hoursText));

    trim_in_place(idText);
    trim_in_place(record->name);
    trim_in_place(record->position);
    trim_in_place(salaryText);
    trim_in_place(hoursText);

    if (!parse_positive_integer(idText, &record->employeeId)) {
        show_error(g_mainWindow, "Invalid Employee ID",
                   "Employee ID must be a positive whole number.");
        SetFocus(g_editId);
        return 0;
    }

    if (record->name[0] == '\0') {
        show_error(g_mainWindow, "Invalid Name", "Employee name cannot be empty.");
        SetFocus(g_editName);
        return 0;
    }

    if (record->position[0] == '\0') {
        show_error(g_mainWindow, "Invalid Position", "Employee position cannot be empty.");
        SetFocus(g_editPosition);
        return 0;
    }

    if (!parse_nonnegative_double(salaryText, 1000000000.0, &record->salary)) {
        show_error(g_mainWindow, "Invalid Salary",
                   "Salary must be a valid non-negative number.");
        SetFocus(g_editSalary);
        return 0;
    }

    if (!parse_nonnegative_double(hoursText, 744.0, &record->hoursWorked)) {
        show_error(g_mainWindow, "Invalid Hours",
                   "Hours worked must be between 0 and 744.");
        SetFocus(g_editHours);
        return 0;
    }

    return 1;
}

static void clear_form(void) {
    SetWindowTextA(g_editId, "");
    SetWindowTextA(g_editName, "");
    SetWindowTextA(g_editPosition, "");
    SetWindowTextA(g_editSalary, "");
    SetWindowTextA(g_editHours, "");
    g_selectedEmployeeId = -1;
    ListView_SetItemState(g_listRecords, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    SetFocus(g_editId);
}

static void list_insert_record(int row, const PayrollRecord *record) {
    LVITEMA item;
    char buffer[64];

    memset(&item, 0, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = row;
    item.iSubItem = 0;
    snprintf(buffer, sizeof(buffer), "%d", record->employeeId);
    item.pszText = buffer;
    item.lParam = record->employeeId;
    ListView_InsertItem(g_listRecords, &item);

    ListView_SetItemText(g_listRecords, row, 1, (LPSTR)record->name);
    ListView_SetItemText(g_listRecords, row, 2, (LPSTR)record->position);

    snprintf(buffer, sizeof(buffer), "%.2f", record->salary);
    ListView_SetItemText(g_listRecords, row, 3, buffer);

    snprintf(buffer, sizeof(buffer), "%.2f", record->hoursWorked);
    ListView_SetItemText(g_listRecords, row, 4, buffer);

    snprintf(buffer, sizeof(buffer), "%.2f", record->salary * record->hoursWorked);
    ListView_SetItemText(g_listRecords, row, 5, buffer);
}

static void refresh_list(const char *nameFilter, int idFilter, int useIdFilter) {
    size_t index;
    int row = 0;

    ListView_DeleteAllItems(g_listRecords);

    for (index = 0U; index < g_database.count; ++index) {
        const PayrollRecord *record = &g_database.records[index];
        int include = 1;

        if (useIdFilter) {
            include = record->employeeId == idFilter;
        } else if (nameFilter != NULL && nameFilter[0] != '\0') {
            include = payroll_name_contains(record, nameFilter);
        }

        if (include) {
            list_insert_record(row++, record);
        }
    }

    if (useIdFilter || (nameFilter != NULL && nameFilter[0] != '\0')) {
        char message[160];
        snprintf(message, sizeof(message), "Search complete: %d matching record%s.",
                 row, row == 1 ? "" : "s");
        set_status(message);
    } else {
        set_status_count("Showing all payroll records");
    }
}

static void populate_form_from_selected_row(void) {
    int selectedRow;
    LVITEMA item;
    int databaseIndex;
    const PayrollRecord *record;
    char buffer[64];

    selectedRow = ListView_GetNextItem(g_listRecords, -1, LVNI_SELECTED);
    if (selectedRow < 0) {
        return;
    }

    memset(&item, 0, sizeof(item));
    item.mask = LVIF_PARAM;
    item.iItem = selectedRow;
    if (!ListView_GetItem(g_listRecords, &item)) {
        return;
    }

    databaseIndex = payroll_find_index_by_id(&g_database, (int)item.lParam);
    if (databaseIndex < 0) {
        return;
    }

    record = &g_database.records[databaseIndex];
    g_selectedEmployeeId = record->employeeId;

    snprintf(buffer, sizeof(buffer), "%d", record->employeeId);
    SetWindowTextA(g_editId, buffer);
    SetWindowTextA(g_editName, record->name);
    SetWindowTextA(g_editPosition, record->position);
    snprintf(buffer, sizeof(buffer), "%.2f", record->salary);
    SetWindowTextA(g_editSalary, buffer);
    snprintf(buffer, sizeof(buffer), "%.2f", record->hoursWorked);
    SetWindowTextA(g_editHours, buffer);

    set_status("Record selected. Edit the fields and click Update Selected.");
}

static void add_record(void) {
    PayrollRecord record;
    PayrollResult result;

    if (!get_record_from_form(&record)) {
        return;
    }

    result = payroll_add(&g_database, &record);
    if (result != PAYROLL_OK) {
        show_result_error(g_mainWindow, "Could Not Add Record", result);
        return;
    }

    g_isDirty = 1;
    clear_form();
    SetWindowTextA(g_editSearch, "");
    refresh_list(NULL, 0, 0);
    set_status_count("Employee record added successfully");
}

static void update_record(void) {
    PayrollRecord record;
    PayrollResult result;

    if (g_selectedEmployeeId <= 0) {
        show_error(g_mainWindow, "No Record Selected",
                   "Select a payroll record from the table before updating it.");
        return;
    }

    if (!get_record_from_form(&record)) {
        return;
    }

    result = payroll_update(&g_database, g_selectedEmployeeId, &record);
    if (result != PAYROLL_OK) {
        show_result_error(g_mainWindow, "Could Not Update Record", result);
        return;
    }

    g_selectedEmployeeId = record.employeeId;
    g_isDirty = 1;
    SetWindowTextA(g_editSearch, "");
    refresh_list(NULL, 0, 0);
    clear_form();
    set_status_count("Employee record updated successfully");
}

static void delete_selected_record(void) {
    PayrollResult result;
    char prompt[180];

    if (g_selectedEmployeeId <= 0) {
        show_error(g_mainWindow, "No Record Selected",
                   "Select a payroll record from the table before deleting it.");
        return;
    }

    snprintf(prompt, sizeof(prompt),
             "Delete employee record ID %d?\n\nThis action cannot be undone unless you reload an older saved file.",
             g_selectedEmployeeId);

    if (MessageBoxA(g_mainWindow, prompt, "Confirm Delete",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return;
    }

    result = payroll_delete(&g_database, g_selectedEmployeeId);
    if (result != PAYROLL_OK) {
        show_result_error(g_mainWindow, "Could Not Delete Record", result);
        return;
    }

    g_isDirty = 1;
    clear_form();
    SetWindowTextA(g_editSearch, "");
    refresh_list(NULL, 0, 0);
    set_status_count("Employee record deleted");
}

static int query_looks_like_id(const char *query, int *id) {
    const char *cursor = query;

    if (query == NULL || query[0] == '\0') {
        return 0;
    }

    while (*cursor != '\0') {
        if (!isdigit((unsigned char)*cursor)) {
            return 0;
        }
        ++cursor;
    }

    return parse_positive_integer(query, id);
}

static void search_records(void) {
    char query[PAYROLL_NAME_LENGTH];
    int id;

    GetWindowTextA(g_editSearch, query, sizeof(query));
    trim_in_place(query);

    if (query[0] == '\0') {
        refresh_list(NULL, 0, 0);
        return;
    }

    if (query_looks_like_id(query, &id)) {
        refresh_list(NULL, id, 1);
    } else {
        refresh_list(query, 0, 0);
    }
}

static int choose_data_file(HWND owner, int saveMode, char *output, DWORD outputSize) {
    OPENFILENAMEA dialog;
    char filename[MAX_PATH] = "";

    if (output == NULL || outputSize == 0U) {
        return 0;
    }

    if (g_currentFile[0] != '\0') {
        strncpy(filename, g_currentFile, sizeof(filename) - 1U);
        filename[sizeof(filename) - 1U] = '\0';
    }

    memset(&dialog, 0, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = "Payroll Data Files (*.dat)\0*.dat\0All Files (*.*)\0*.*\0\0";
    dialog.lpstrFile = filename;
    dialog.nMaxFile = sizeof(filename);
    dialog.lpstrDefExt = "dat";
    dialog.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    if (saveMode) {
        dialog.Flags |= OFN_OVERWRITEPROMPT;
        if (!GetSaveFileNameA(&dialog)) {
            return 0;
        }
    } else {
        dialog.Flags |= OFN_FILEMUSTEXIST;
        if (!GetOpenFileNameA(&dialog)) {
            return 0;
        }
    }

    strncpy(output, filename, outputSize - 1U);
    output[outputSize - 1U] = '\0';
    return 1;
}

static int save_to_file(const char *filename, int showConfirmation) {
    PayrollResult result;
    char message[MAX_PATH + 80];

    result = payroll_save(&g_database, filename);
    if (result != PAYROLL_OK) {
        show_result_error(g_mainWindow, "Save Failed", result);
        return 0;
    }

    strncpy(g_currentFile, filename, sizeof(g_currentFile) - 1U);
    g_currentFile[sizeof(g_currentFile) - 1U] = '\0';
    g_isDirty = 0;
    snprintf(message, sizeof(message), "Saved %lu record%s to %s",
             (unsigned long)g_database.count,
             g_database.count == 1U ? "" : "s",
             g_currentFile);
    set_status(message);

    if (showConfirmation) {
        MessageBoxA(g_mainWindow, message, "Payroll Data Saved", MB_OK | MB_ICONINFORMATION);
    }
    return 1;
}

static void save_as(void) {
    char filename[MAX_PATH];
    if (choose_data_file(g_mainWindow, 1, filename, sizeof(filename))) {
        save_to_file(filename, 1);
    }
}

static void save_current(void) {
    if (g_currentFile[0] == '\0') {
        save_as();
    } else {
        save_to_file(g_currentFile, 1);
    }
}

static int confirm_discard_or_save_changes(void) {
    int answer;

    if (!g_isDirty) {
        return 1;
    }

    answer = MessageBoxA(g_mainWindow,
                         "There are unsaved payroll changes.\n\nSave them before continuing?",
                         "Unsaved Changes",
                         MB_YESNOCANCEL | MB_ICONQUESTION);

    if (answer == IDCANCEL) {
        return 0;
    }
    if (answer == IDYES) {
        return save_to_file(g_currentFile, 0);
    }
    return 1;
}

static void load_from_file_dialog(void) {
    char filename[MAX_PATH];
    PayrollDatabase loaded;
    PayrollResult result;
    char message[MAX_PATH + 80];

    if (!confirm_discard_or_save_changes()) {
        return;
    }

    if (!choose_data_file(g_mainWindow, 0, filename, sizeof(filename))) {
        return;
    }

    payroll_init(&loaded);
    result = payroll_load(&loaded, filename);
    if (result != PAYROLL_OK) {
        show_result_error(g_mainWindow, "Load Failed", result);
        return;
    }

    g_database = loaded;
    strncpy(g_currentFile, filename, sizeof(g_currentFile) - 1U);
    g_currentFile[sizeof(g_currentFile) - 1U] = '\0';
    g_isDirty = 0;
    clear_form();
    SetWindowTextA(g_editSearch, "");
    refresh_list(NULL, 0, 0);
    snprintf(message, sizeof(message), "Loaded %lu record%s from %s",
             (unsigned long)g_database.count,
             g_database.count == 1U ? "" : "s",
             g_currentFile);
    set_status(message);
}

static void try_load_default_file(void) {
    PayrollResult result = payroll_load(&g_database, DEFAULT_DATA_FILE);

    if (result == PAYROLL_OK) {
        strncpy(g_currentFile, DEFAULT_DATA_FILE, sizeof(g_currentFile) - 1U);
        g_currentFile[sizeof(g_currentFile) - 1U] = '\0';
        refresh_list(NULL, 0, 0);
        set_status_count("Default payroll data loaded");
    } else {
        payroll_init(&g_database);
        refresh_list(NULL, 0, 0);
        set_status_count("Ready - add the first employee record");
    }
}

static HMENU create_main_menu(void) {
    HMENU menuBar = CreateMenu();
    HMENU fileMenu = CreatePopupMenu();
    HMENU recordsMenu = CreatePopupMenu();
    HMENU helpMenu = CreatePopupMenu();

    AppendMenuA(fileMenu, MF_STRING, ID_FILE_LOAD, "&Load...\tCtrl+O");
    AppendMenuA(fileMenu, MF_STRING, ID_FILE_SAVE, "&Save\tCtrl+S");
    AppendMenuA(fileMenu, MF_STRING, ID_FILE_SAVE_AS, "Save &As...");
    AppendMenuA(fileMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(fileMenu, MF_STRING, ID_FILE_EXIT, "E&xit");

    AppendMenuA(recordsMenu, MF_STRING, ID_RECORD_ADD, "&Add Record");
    AppendMenuA(recordsMenu, MF_STRING, ID_RECORD_UPDATE, "&Update Selected");
    AppendMenuA(recordsMenu, MF_STRING, ID_RECORD_DELETE, "&Delete Selected");
    AppendMenuA(recordsMenu, MF_STRING, ID_RECORD_CLEAR, "&Clear Form");

    AppendMenuA(helpMenu, MF_STRING, ID_HELP_ABOUT, "&About");

    AppendMenuA(menuBar, MF_POPUP, (UINT_PTR)fileMenu, "&File");
    AppendMenuA(menuBar, MF_POPUP, (UINT_PTR)recordsMenu, "&Records");
    AppendMenuA(menuBar, MF_POPUP, (UINT_PTR)helpMenu, "&Help");

    return menuBar;
}

static HWND create_label(HWND parent, const char *text, int x, int y, int width, int height) {
    HWND label = CreateWindowExA(0, "STATIC", text,
                                 WS_CHILD | WS_VISIBLE,
                                 x, y, width, height,
                                 parent, NULL, GetModuleHandle(NULL), NULL);
    apply_font(label, g_fontNormal);
    return label;
}

static HWND create_edit(HWND parent, int id, int x, int y, int width, int height, DWORD extraStyle) {
    HWND edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | extraStyle,
                                x, y, width, height,
                                parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);
    apply_font(edit, g_fontNormal);
    return edit;
}

static HWND create_button(HWND parent, const char *text, int id, int x, int y, int width, int height) {
    HWND button = CreateWindowExA(0, "BUTTON", text,
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                  x, y, width, height,
                                  parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);
    apply_font(button, g_fontNormal);
    return button;
}

static void initialize_list_columns(void) {
    LVCOLUMNA column;
    const char *titles[] = {"Employee ID", "Name", "Position", "Salary / Rate", "Hours", "Calculated Pay"};
    int widths[] = {95, 180, 155, 110, 85, 125};
    int index;

    memset(&column, 0, sizeof(column));
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

    for (index = 0; index < 6; ++index) {
        column.iSubItem = index;
        column.pszText = (LPSTR)titles[index];
        column.cx = widths[index];
        ListView_InsertColumn(g_listRecords, index, &column);
    }
}

static void create_controls(HWND window) {
    HWND title;
    HWND formGroup;
    HWND searchGroup;

    title = create_label(window, APP_TITLE, 24, 16, 800, 36);
    apply_font(title, g_fontTitle);
    create_label(window,
                 "Native Windows C application for employee payroll records",
                 26, 52, 760, 22);

    formGroup = CreateWindowExA(0, "BUTTON", "Employee Details",
                                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                20, 90, 320, 400,
                                window, NULL, GetModuleHandle(NULL), NULL);
    apply_font(formGroup, g_fontNormal);

    create_label(window, "Employee ID", 42, 120, 125, 22);
    g_editId = create_edit(window, IDC_EDIT_ID, 42, 144, 275, 28, ES_NUMBER);

    create_label(window, "Full Name", 42, 182, 125, 22);
    g_editName = create_edit(window, IDC_EDIT_NAME, 42, 206, 275, 28, 0);
    SendMessageA(g_editName, EM_SETLIMITTEXT, PAYROLL_NAME_LENGTH - 1, 0);

    create_label(window, "Position", 42, 244, 125, 22);
    g_editPosition = create_edit(window, IDC_EDIT_POSITION, 42, 268, 275, 28, 0);
    SendMessageA(g_editPosition, EM_SETLIMITTEXT, PAYROLL_POSITION_LENGTH - 1, 0);

    create_label(window, "Salary / Hourly Rate", 42, 306, 180, 22);
    g_editSalary = create_edit(window, IDC_EDIT_SALARY, 42, 330, 130, 28, 0);

    create_label(window, "Hours Worked", 188, 306, 120, 22);
    g_editHours = create_edit(window, IDC_EDIT_HOURS, 188, 330, 129, 28, 0);

    g_btnAdd = create_button(window, "Add Record", IDC_BUTTON_ADD, 42, 378, 130, 34);
    g_btnUpdate = create_button(window, "Update Selected", IDC_BUTTON_UPDATE, 187, 378, 130, 34);
    g_btnDelete = create_button(window, "Delete Selected", IDC_BUTTON_DELETE, 42, 423, 130, 34);
    g_btnClear = create_button(window, "Clear Form", IDC_BUTTON_CLEAR, 187, 423, 130, 34);

    searchGroup = CreateWindowExA(0, "BUTTON", "Search",
                                  WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                  20, 505, 320, 105,
                                  window, NULL, GetModuleHandle(NULL), NULL);
    apply_font(searchGroup, g_fontNormal);

    g_editSearch = create_edit(window, IDC_EDIT_SEARCH, 42, 535, 275, 28, 0);
    SendMessageA(g_editSearch, EM_SETCUEBANNER, TRUE, (LPARAM)L"Employee ID or name");
    g_btnSearch = create_button(window, "Search", IDC_BUTTON_SEARCH, 42, 571, 130, 30);
    g_btnShowAll = create_button(window, "Show All", IDC_BUTTON_SHOWALL, 187, 571, 130, 30);

    g_recordsGroup = CreateWindowExA(0, "BUTTON", "Payroll Records",
                                   WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                   360, 90, 700, 520,
                                   window, NULL, GetModuleHandle(NULL), NULL);
    apply_font(g_recordsGroup, g_fontNormal);

    g_listRecords = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                    LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                    378, 120, 664, 430,
                                    window, (HMENU)(INT_PTR)IDC_LIST_RECORDS,
                                    GetModuleHandle(NULL), NULL);
    apply_font(g_listRecords, g_fontNormal);
    ListView_SetExtendedListViewStyle(g_listRecords,
                                      LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES |
                                      LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    initialize_list_columns();

    g_btnSave = create_button(window, "Save Data", IDC_BUTTON_SAVE, 778, 564, 125, 34);
    g_btnLoad = create_button(window, "Load Data", IDC_BUTTON_LOAD, 917, 564, 125, 34);

    g_statusBar = CreateWindowExA(0, STATUSCLASSNAMEA, "Ready",
                                  WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                  0, 0, 0, 0,
                                  window, (HMENU)(INT_PTR)IDC_STATUS_BAR,
                                  GetModuleHandle(NULL), NULL);
    apply_font(g_statusBar, g_fontNormal);
}

static void resize_controls(HWND window, int clientWidth, int clientHeight) {
    int statusHeight = 24;
    int leftWidth = 320;
    int margin = 20;
    int listX = margin + leftWidth + 20;
    int listWidth = clientWidth - listX - margin;
    int recordsHeight = clientHeight - 90 - statusHeight - 20;
    int listHeight = recordsHeight - 90;

    (void)window;

    if (listWidth < 500) {
        listWidth = 500;
    }
    if (recordsHeight < 400) {
        recordsHeight = 400;
    }
    if (listHeight < 300) {
        listHeight = 300;
    }

    MoveWindow(g_recordsGroup, listX, 90, listWidth, recordsHeight, TRUE);
    MoveWindow(g_listRecords,
               listX + 18, 120, listWidth - 36, listHeight, TRUE);
    MoveWindow(g_btnSave,
               listX + listWidth - 282, 120 + listHeight + 14, 125, 34, TRUE);
    MoveWindow(g_btnLoad,
               listX + listWidth - 143, 120 + listHeight + 14, 125, 34, TRUE);
    MoveWindow(g_statusBar, 0, 0, 0, 0, TRUE);
}

static void show_about(void) {
    MessageBoxA(g_mainWindow,
                "Payroll Record Management System\n\n"
                "Built in C using the native Win32 API.\n"
                "Supports add, display, search, update, delete, save, and load operations.\n\n"
                "Data is saved in a versioned binary .dat file.",
                "About",
                MB_OK | MB_ICONINFORMATION);
}

static LRESULT CALLBACK window_procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_mainWindow = window;
            SetMenu(window, create_main_menu());
            create_controls(window);
            try_load_default_file();
            return 0;

        case WM_SIZE:
            resize_controls(window, LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_GETMINMAXINFO: {
            MINMAXINFO *limits = (MINMAXINFO *)lParam;
            limits->ptMinTrackSize.x = 980;
            limits->ptMinTrackSize.y = 650;
            return 0;
        }

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BUTTON_ADD:
                case ID_RECORD_ADD:
                    add_record();
                    return 0;
                case IDC_BUTTON_UPDATE:
                case ID_RECORD_UPDATE:
                    update_record();
                    return 0;
                case IDC_BUTTON_DELETE:
                case ID_RECORD_DELETE:
                    delete_selected_record();
                    return 0;
                case IDC_BUTTON_CLEAR:
                case ID_RECORD_CLEAR:
                    clear_form();
                    set_status("Form cleared.");
                    return 0;
                case IDC_BUTTON_SEARCH:
                    search_records();
                    return 0;
                case IDC_BUTTON_SHOWALL:
                    SetWindowTextA(g_editSearch, "");
                    refresh_list(NULL, 0, 0);
                    return 0;
                case IDC_BUTTON_SAVE:
                case ID_FILE_SAVE:
                    save_current();
                    return 0;
                case ID_FILE_SAVE_AS:
                    save_as();
                    return 0;
                case IDC_BUTTON_LOAD:
                case ID_FILE_LOAD:
                    load_from_file_dialog();
                    return 0;
                case ID_FILE_EXIT:
                    SendMessage(window, WM_CLOSE, 0, 0);
                    return 0;
                case ID_HELP_ABOUT:
                    show_about();
                    return 0;
                default:
                    break;
            }
            return 0;

        case WM_NOTIFY:
            if (((LPNMHDR)lParam)->idFrom == IDC_LIST_RECORDS) {
                if (((LPNMHDR)lParam)->code == LVN_ITEMCHANGED) {
                    LPNMLISTVIEW change = (LPNMLISTVIEW)lParam;
                    if ((change->uNewState & LVIS_SELECTED) != 0U &&
                        (change->uOldState & LVIS_SELECTED) == 0U) {
                        populate_form_from_selected_row();
                    }
                } else if (((LPNMHDR)lParam)->code == NM_DBLCLK) {
                    populate_form_from_selected_row();
                    SetFocus(g_editName);
                }
            }
            return 0;

        case WM_CTLCOLORSTATIC:
            SetBkColor((HDC)wParam, RGB(245, 247, 250));
            SetTextColor((HDC)wParam, RGB(32, 41, 56));
            return (LRESULT)g_backgroundBrush;

        case WM_ERASEBKGND: {
            RECT rectangle;
            GetClientRect(window, &rectangle);
            FillRect((HDC)wParam, &rectangle, g_backgroundBrush);
            return 1;
        }

        case WM_CLOSE:
            if (confirm_discard_or_save_changes()) {
                DestroyWindow(window);
            }
            return 0;

        case WM_DESTROY:
            if (g_fontNormal != NULL) {
                DeleteObject(g_fontNormal);
            }
            if (g_fontTitle != NULL) {
                DeleteObject(g_fontTitle);
            }
            if (g_backgroundBrush != NULL) {
                DeleteObject(g_backgroundBrush);
            }
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcA(window, message, wParam, lParam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance,
                   LPSTR commandLine, int showCommand) {
    INITCOMMONCONTROLSEX controls;
    WNDCLASSEXA windowClass;
    HWND window;
    MSG message;
    ACCEL acceleratorEntries[2];
    HACCEL acceleratorTable;

    (void)previousInstance;
    (void)commandLine;

    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    g_backgroundBrush = CreateSolidBrush(RGB(245, 247, 250));
    g_fontNormal = CreateFontA(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
    g_fontTitle = CreateFontA(-28, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");

    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = window_procedure;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    windowClass.hbrBackground = g_backgroundBrush;
    windowClass.lpszClassName = APP_CLASS_NAME;
    windowClass.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExA(&windowClass)) {
        MessageBoxA(NULL, "Could not register the application window class.",
                    APP_TITLE, MB_OK | MB_ICONERROR);
        return 1;
    }

    payroll_init(&g_database);

    window = CreateWindowExA(0, APP_CLASS_NAME, APP_TITLE,
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1120, 710,
                             NULL, NULL, instance, NULL);

    if (window == NULL) {
        MessageBoxA(NULL, "Could not create the application window.",
                    APP_TITLE, MB_OK | MB_ICONERROR);
        return 1;
    }

    acceleratorEntries[0].fVirt = FVIRTKEY | FCONTROL;
    acceleratorEntries[0].key = 'O';
    acceleratorEntries[0].cmd = ID_FILE_LOAD;
    acceleratorEntries[1].fVirt = FVIRTKEY | FCONTROL;
    acceleratorEntries[1].key = 'S';
    acceleratorEntries[1].cmd = ID_FILE_SAVE;
    acceleratorTable = CreateAcceleratorTableA(acceleratorEntries, 2);

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        if (acceleratorTable == NULL ||
            !TranslateAcceleratorA(window, acceleratorTable, &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }

    if (acceleratorTable != NULL) {
        DestroyAcceleratorTable(acceleratorTable);
    }

    return (int)message.wParam;
}
