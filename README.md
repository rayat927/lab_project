# Payroll Record Management System (C + Windows GUI)

A complete native Windows desktop payroll-record application written in C. The GUI uses the Win32 API already included with Windows and MinGW, so no third-party GUI framework is required.

## Features

- Add employee payroll records
- Display all records in a Windows table
- Search by exact employee ID or partial employee name
- Select and update an existing record
- Delete a selected record with confirmation
- Save and load versioned binary `.dat` files
- Automatic attempt to load `payroll.dat` at startup
- Input validation and friendly error messages
- Unsaved-changes warning
- Code separated into GUI and payroll logic modules

## Project Files

- `PayrollManagementSystem.c` - Win32 GUI and application controller
- `payroll.c` / `payroll.h` - data structure, CRUD operations, validation, search, and file persistence
- `resource.h` - menu and control identifiers
- `PayrollManagementSystem.rc` - embeds the Windows visual-style manifest
- `PayrollManagementSystem.exe.manifest` - enables modern Windows controls
- `PayrollManagementSystem.cbp` - Code::Blocks project file
- `tests/test_payroll.c` - small test program for the non-GUI business logic
- `REPORT.md` and `Payroll_Project_Report.docx` - implementation report

## How to Run in Code::Blocks

### 1. Install the correct Code::Blocks package

Download and install a Code::Blocks package that includes MinGW. During installation, keep the GNU GCC compiler selected.

### 2. Open the project

1. Extract the ZIP.
2. Open Code::Blocks.
3. Select **File > Open**.
4. Open `PayrollManagementSystem.cbp`.
5. Choose the **Debug** or **Release** target from the toolbar.
6. Press **F9** or choose **Build > Build and Run**.

The executable is created in:

- `bin/Debug/PayrollManagementSystem.exe`, or
- `bin/Release/PayrollManagementSystem.exe`

### 3. If Code::Blocks asks for a compiler

Open **Settings > Compiler**, choose **GNU GCC Compiler**, and select **Set as default**. Under **Toolchain executables**, confirm that the compiler directory points to the MinGW folder installed with Code::Blocks.

### 4. Required linker libraries

The supplied project already links these Windows libraries:

- `comctl32` for ListView and Status Bar controls
- `comdlg32` for Open/Save dialogs
- `gdi32` for fonts and drawing

No library download is necessary.

## Application Tutorial

### Add a record

1. Enter a positive Employee ID.
2. Enter the employee name and position.
3. Enter salary/rate and hours worked.
4. Click **Add Record**.

Employee IDs must be unique. Hours must be between 0 and 744.

### View and select records

All records appear in the table. Click a row to load its data into the form. Double-clicking a row also focuses the name field for editing.

### Search

- Type only digits to search by exact employee ID.
- Type text to search employee names using a case-insensitive partial match.
- Click **Show All** to remove the filter.

### Update a record

1. Select a row.
2. Edit the form fields.
3. Click **Update Selected**.

The Employee ID may also be changed, provided the new ID is not already used.

### Delete a record

Select a row and click **Delete Selected**. The program requests confirmation before deleting it.

### Save and load data

- Click **Save Data** or use **File > Save**.
- Use **File > Save As** to choose another `.dat` file.
- Click **Load Data** or use **File > Load** to open a saved database.
- The program attempts to load `payroll.dat` automatically when it starts.

## Running the Core Test

The GUI is a Windows application, but the payroll logic is portable C. From a terminal with GCC:

```bash
gcc -std=c11 -Wall -Wextra tests/test_payroll.c payroll.c -o test_payroll
./test_payroll
```

On Windows Command Prompt, run `test_payroll.exe` after compiling.

## Design Notes

The `salary` field is stored exactly as requested. The final table also shows `Calculated Pay = salary x hoursWorked` as a helpful derived value; it is not stored separately.

The data file has a magic signature and version number. Loading rejects corrupted, oversized, or incompatible files rather than copying unsafe data into the application.

## Common Problems

### `windows.h: No such file or directory`

You opened the code with a non-Windows compiler. Use Code::Blocks with MinGW on Windows and open the included `.cbp` project.

### Undefined reference to ListView or common-control functions

Open **Project > Build options > Linker settings** and confirm `comctl32`, `comdlg32`, and `gdi32` are present.

### The application opens a console window

Confirm the linker option `-mwindows` is present. It is already configured in the supplied project.
