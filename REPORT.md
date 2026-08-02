# Payroll Record Management System - Design and Implementation Report

## 1. Project Objective

The project is a native Windows payroll-record management application developed in the C programming language. It provides a graphical interface for creating, viewing, searching, updating, deleting, saving, and loading employee payroll records.

## 2. Technology Choice

The graphical interface uses the Win32 API rather than a third-party toolkit. Win32 was selected because it is included with Windows and the MinGW compiler shipped with common Code::Blocks distributions. This reduces setup work and produces a real Windows executable without requiring an external runtime.

## 3. Data Design

Each employee is represented by a `PayrollRecord` structure containing:

- `employeeId` - unique positive integer
- `name` - employee full name
- `position` - employee job title
- `salary` - numeric salary or rate
- `hoursWorked` - number of hours recorded for the pay period

A `PayrollDatabase` structure contains a fixed array of up to 500 records and a record count. This directly satisfies the requirement to use an array while keeping record management centralized.

## 4. Program Architecture

The project separates responsibilities into two layers:

1. `payroll.c` and `payroll.h` implement the data model, CRUD operations, searching, validation, result codes, and file persistence.
2. `PayrollManagementSystem.c` implements the Windows GUI, menu commands, event handling, forms, table display, file dialogs, and user messages.

This separation improves readability, testing, and maintainability. The business logic can be tested without launching the GUI.

## 5. Implemented Functions

- `payroll_add` validates and inserts a unique employee record.
- `payroll_find_index_by_id` performs ID lookup.
- `payroll_name_contains` performs case-insensitive partial-name searching.
- `payroll_update` replaces a selected record and prevents duplicate IDs.
- `payroll_delete` removes a record and shifts the remaining array elements.
- `payroll_save` writes a versioned binary data file.
- `payroll_load` validates and reads a binary data file into a temporary database before replacing active data.

## 6. GUI Design

The main window contains:

- An Employee Details panel with validated input fields
- Add, Update, Delete, and Clear buttons
- A search field supporting ID or name queries
- A ListView table displaying every payroll record
- Save and Load buttons
- File, Records, and Help menus
- A status bar showing operation feedback and record counts

Selecting a table row copies its values into the form. This gives the user a clear update workflow and reduces typing errors.

## 7. Input Validation and Error Handling

The program checks that:

- Employee ID is a positive whole number
- IDs remain unique
- Name and position are not empty
- Salary is numeric and non-negative
- Hours worked are between 0 and 744
- The array capacity is not exceeded
- Files can be opened, read, and written
- Loaded files contain the correct signature, version, count, and valid records

Errors are reported with Windows message boxes. The application also warns users before discarding unsaved changes or deleting a record.

## 8. File Format

Records are stored in a binary `.dat` file. The file begins with:

- An eight-byte magic signature
- A file-format version
- The number of records

Each fixed-size record is then written in a consistent order. The loader first reads into a temporary database and only replaces current application data after the entire file passes validation.

## 9. Maintainability

Named constants are used for field lengths, maximum records, and control identifiers. Payroll operations return a `PayrollResult` status rather than displaying interface messages directly. This avoids mixing data logic with presentation logic and makes future extensions easier.

Possible future improvements include CSV export, sorting, tax and deduction fields, user authentication, database storage, printable payslips, and reporting charts.

## 10. Conclusion

The completed project satisfies the requested structure, array management, CRUD functions, searching, persistent file storage, validation, and menu navigation. It goes beyond a console program by providing a native Windows GUI that can be built with Code::Blocks and MinGW without third-party GUI libraries.
