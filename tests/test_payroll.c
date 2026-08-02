#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../payroll.h"

static PayrollRecord make_record(int id, const char *name, const char *position,
                                 double salary, double hours) {
    PayrollRecord record;
    memset(&record, 0, sizeof(record));
    record.employeeId = id;
    snprintf(record.name, sizeof(record.name), "%s", name);
    snprintf(record.position, sizeof(record.position), "%s", position);
    record.salary = salary;
    record.hoursWorked = hours;
    return record;
}

int main(void) {
    PayrollDatabase database;
    PayrollDatabase loaded;
    PayrollRecord first = make_record(101, "Amina Rahman", "Designer", 750.0, 160.0);
    PayrollRecord second = make_record(102, "Tanvir Hasan", "Developer", 900.0, 172.5);
    PayrollRecord changed = make_record(103, "Amina Rahman", "Senior Designer", 850.0, 165.0);

    payroll_init(&database);
    assert(database.count == 0U);
    assert(payroll_add(&database, &first) == PAYROLL_OK);
    assert(payroll_add(&database, &second) == PAYROLL_OK);
    assert(payroll_add(&database, &first) == PAYROLL_ERROR_DUPLICATE_ID);
    assert(payroll_find_index_by_id(&database, 102) == 1);
    assert(payroll_name_contains(&first, "amina"));
    assert(payroll_update(&database, 101, &changed) == PAYROLL_OK);
    assert(payroll_find_index_by_id(&database, 101) == -1);
    assert(payroll_find_index_by_id(&database, 103) == 0);
    assert(payroll_save(&database, "test_payroll.dat") == PAYROLL_OK);

    payroll_init(&loaded);
    assert(payroll_load(&loaded, "test_payroll.dat") == PAYROLL_OK);
    assert(loaded.count == 2U);
    assert(strcmp(loaded.records[0].position, "Senior Designer") == 0);
    assert(payroll_delete(&loaded, 102) == PAYROLL_OK);
    assert(loaded.count == 1U);

    remove("test_payroll.dat");
    puts("All payroll core tests passed.");
    return 0;
}
