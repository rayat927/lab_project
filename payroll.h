#ifndef PAYROLL_H
#define PAYROLL_H

#include <stddef.h>

#define MAX_PAYROLL_RECORDS 500
#define PAYROLL_NAME_LENGTH 100
#define PAYROLL_POSITION_LENGTH 80

typedef struct {
    int employeeId;
    char name[PAYROLL_NAME_LENGTH];
    char position[PAYROLL_POSITION_LENGTH];
    double salary;
    double hoursWorked;
} PayrollRecord;

typedef struct {
    PayrollRecord records[MAX_PAYROLL_RECORDS];
    size_t count;
} PayrollDatabase;

typedef enum {
    PAYROLL_OK = 0,
    PAYROLL_ERROR_INVALID_ARGUMENT,
    PAYROLL_ERROR_DATABASE_FULL,
    PAYROLL_ERROR_DUPLICATE_ID,
    PAYROLL_ERROR_NOT_FOUND,
    PAYROLL_ERROR_FILE_OPEN,
    PAYROLL_ERROR_FILE_READ,
    PAYROLL_ERROR_FILE_WRITE,
    PAYROLL_ERROR_INVALID_FILE
} PayrollResult;

void payroll_init(PayrollDatabase *database);
PayrollResult payroll_add(PayrollDatabase *database, const PayrollRecord *record);
int payroll_find_index_by_id(const PayrollDatabase *database, int employeeId);
PayrollResult payroll_update(PayrollDatabase *database, int originalEmployeeId,
                             const PayrollRecord *updatedRecord);
PayrollResult payroll_delete(PayrollDatabase *database, int employeeId);
int payroll_name_contains(const PayrollRecord *record, const char *query);
PayrollResult payroll_save(const PayrollDatabase *database, const char *filename);
PayrollResult payroll_load(PayrollDatabase *database, const char *filename);
const char *payroll_result_message(PayrollResult result);

#endif
