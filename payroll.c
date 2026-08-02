#include "payroll.h"

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const unsigned char FILE_MAGIC[8] = {'P', 'A', 'Y', 'R', 'O', 'L', 'L', '1'};
static const uint32_t FILE_VERSION = 1U;

static int string_is_empty(const char *text) {
    if (text == NULL) {
        return 1;
    }

    while (*text != '\0') {
        if (!isspace((unsigned char)*text)) {
            return 0;
        }
        ++text;
    }
    return 1;
}

static int record_is_valid(const PayrollRecord *record) {
    return record != NULL &&
           record->employeeId > 0 &&
           !string_is_empty(record->name) &&
           !string_is_empty(record->position) &&
           isfinite(record->salary) &&
           record->salary >= 0.0 &&
           isfinite(record->hoursWorked) &&
           record->hoursWorked >= 0.0 &&
           record->hoursWorked <= 744.0;
}

static int write_exact(FILE *file, const void *data, size_t size) {
    return fwrite(data, 1U, size, file) == size;
}

static int read_exact(FILE *file, void *data, size_t size) {
    return fread(data, 1U, size, file) == size;
}

static int char_equal_ignore_case(char left, char right) {
    return tolower((unsigned char)left) == tolower((unsigned char)right);
}

static int contains_ignore_case(const char *text, const char *query) {
    size_t textLength;
    size_t queryLength;
    size_t i;
    size_t j;

    if (text == NULL || query == NULL) {
        return 0;
    }

    textLength = strlen(text);
    queryLength = strlen(query);

    if (queryLength == 0U) {
        return 1;
    }

    if (queryLength > textLength) {
        return 0;
    }

    for (i = 0U; i <= textLength - queryLength; ++i) {
        for (j = 0U; j < queryLength; ++j) {
            if (!char_equal_ignore_case(text[i + j], query[j])) {
                break;
            }
        }
        if (j == queryLength) {
            return 1;
        }
    }

    return 0;
}

void payroll_init(PayrollDatabase *database) {
    if (database != NULL) {
        memset(database, 0, sizeof(*database));
    }
}

int payroll_find_index_by_id(const PayrollDatabase *database, int employeeId) {
    size_t index;

    if (database == NULL || employeeId <= 0) {
        return -1;
    }

    for (index = 0U; index < database->count; ++index) {
        if (database->records[index].employeeId == employeeId) {
            return (int)index;
        }
    }

    return -1;
}

PayrollResult payroll_add(PayrollDatabase *database, const PayrollRecord *record) {
    if (database == NULL || !record_is_valid(record)) {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    if (database->count >= MAX_PAYROLL_RECORDS) {
        return PAYROLL_ERROR_DATABASE_FULL;
    }

    if (payroll_find_index_by_id(database, record->employeeId) >= 0) {
        return PAYROLL_ERROR_DUPLICATE_ID;
    }

    database->records[database->count] = *record;
    database->records[database->count].name[PAYROLL_NAME_LENGTH - 1] = '\0';
    database->records[database->count].position[PAYROLL_POSITION_LENGTH - 1] = '\0';
    ++database->count;

    return PAYROLL_OK;
}

PayrollResult payroll_update(PayrollDatabase *database, int originalEmployeeId,
                             const PayrollRecord *updatedRecord) {
    int index;
    int duplicateIndex;

    if (database == NULL || originalEmployeeId <= 0 || !record_is_valid(updatedRecord)) {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    index = payroll_find_index_by_id(database, originalEmployeeId);
    if (index < 0) {
        return PAYROLL_ERROR_NOT_FOUND;
    }

    duplicateIndex = payroll_find_index_by_id(database, updatedRecord->employeeId);
    if (duplicateIndex >= 0 && duplicateIndex != index) {
        return PAYROLL_ERROR_DUPLICATE_ID;
    }

    database->records[index] = *updatedRecord;
    database->records[index].name[PAYROLL_NAME_LENGTH - 1] = '\0';
    database->records[index].position[PAYROLL_POSITION_LENGTH - 1] = '\0';

    return PAYROLL_OK;
}

PayrollResult payroll_delete(PayrollDatabase *database, int employeeId) {
    int index;
    size_t moveIndex;

    if (database == NULL || employeeId <= 0) {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    index = payroll_find_index_by_id(database, employeeId);
    if (index < 0) {
        return PAYROLL_ERROR_NOT_FOUND;
    }

    for (moveIndex = (size_t)index; moveIndex + 1U < database->count; ++moveIndex) {
        database->records[moveIndex] = database->records[moveIndex + 1U];
    }

    if (database->count > 0U) {
        --database->count;
        memset(&database->records[database->count], 0, sizeof(PayrollRecord));
    }

    return PAYROLL_OK;
}

int payroll_name_contains(const PayrollRecord *record, const char *query) {
    if (record == NULL) {
        return 0;
    }
    return contains_ignore_case(record->name, query);
}

PayrollResult payroll_save(const PayrollDatabase *database, const char *filename) {
    FILE *file;
    uint32_t version = FILE_VERSION;
    uint32_t count;
    size_t index;
    char temporaryFilename[1024];

    if (database == NULL || filename == NULL || filename[0] == '\0' ||
        database->count > MAX_PAYROLL_RECORDS) {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    if (snprintf(temporaryFilename, sizeof(temporaryFilename), "%s.tmp", filename) < 0) {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    file = fopen(temporaryFilename, "wb");
    if (file == NULL) {
        return PAYROLL_ERROR_FILE_OPEN;
    }

    count = (uint32_t)database->count;

    if (!write_exact(file, FILE_MAGIC, sizeof(FILE_MAGIC)) ||
        !write_exact(file, &version, sizeof(version)) ||
        !write_exact(file, &count, sizeof(count))) {
        fclose(file);
        remove(temporaryFilename);
        return PAYROLL_ERROR_FILE_WRITE;
    }

    for (index = 0U; index < database->count; ++index) {
        const PayrollRecord *record = &database->records[index];
        int32_t id = (int32_t)record->employeeId;

        if (!record_is_valid(record) ||
            !write_exact(file, &id, sizeof(id)) ||
            !write_exact(file, record->name, sizeof(record->name)) ||
            !write_exact(file, record->position, sizeof(record->position)) ||
            !write_exact(file, &record->salary, sizeof(record->salary)) ||
            !write_exact(file, &record->hoursWorked, sizeof(record->hoursWorked))) {
            fclose(file);
            remove(temporaryFilename);
            return PAYROLL_ERROR_FILE_WRITE;
        }
    }

    if (fflush(file) != 0 || fclose(file) != 0) {
        remove(temporaryFilename);
        return PAYROLL_ERROR_FILE_WRITE;
    }

    remove(filename);
    if (rename(temporaryFilename, filename) != 0) {
        remove(temporaryFilename);
        return PAYROLL_ERROR_FILE_WRITE;
    }

    return PAYROLL_OK;
}

PayrollResult payroll_load(PayrollDatabase *database, const char *filename) {
    FILE *file;
    unsigned char magic[sizeof(FILE_MAGIC)];
    uint32_t version;
    uint32_t count;
    uint32_t index;
    PayrollDatabase loadedDatabase;

    if (database == NULL || filename == NULL || filename[0] == '\0') {
        return PAYROLL_ERROR_INVALID_ARGUMENT;
    }

    file = fopen(filename, "rb");
    if (file == NULL) {
        return PAYROLL_ERROR_FILE_OPEN;
    }

    payroll_init(&loadedDatabase);

    if (!read_exact(file, magic, sizeof(magic)) ||
        !read_exact(file, &version, sizeof(version)) ||
        !read_exact(file, &count, sizeof(count))) {
        fclose(file);
        return PAYROLL_ERROR_FILE_READ;
    }

    if (memcmp(magic, FILE_MAGIC, sizeof(FILE_MAGIC)) != 0 ||
        version != FILE_VERSION ||
        count > MAX_PAYROLL_RECORDS) {
        fclose(file);
        return PAYROLL_ERROR_INVALID_FILE;
    }

    for (index = 0U; index < count; ++index) {
        PayrollRecord record;
        int32_t id;

        memset(&record, 0, sizeof(record));

        if (!read_exact(file, &id, sizeof(id)) ||
            !read_exact(file, record.name, sizeof(record.name)) ||
            !read_exact(file, record.position, sizeof(record.position)) ||
            !read_exact(file, &record.salary, sizeof(record.salary)) ||
            !read_exact(file, &record.hoursWorked, sizeof(record.hoursWorked))) {
            fclose(file);
            return PAYROLL_ERROR_FILE_READ;
        }

        record.employeeId = (int)id;
        record.name[PAYROLL_NAME_LENGTH - 1] = '\0';
        record.position[PAYROLL_POSITION_LENGTH - 1] = '\0';

        if (!record_is_valid(&record) ||
            payroll_find_index_by_id(&loadedDatabase, record.employeeId) >= 0) {
            fclose(file);
            return PAYROLL_ERROR_INVALID_FILE;
        }

        loadedDatabase.records[loadedDatabase.count++] = record;
    }

    if (fclose(file) != 0) {
        return PAYROLL_ERROR_FILE_READ;
    }

    *database = loadedDatabase;
    return PAYROLL_OK;
}

const char *payroll_result_message(PayrollResult result) {
    switch (result) {
        case PAYROLL_OK:
            return "Operation completed successfully.";
        case PAYROLL_ERROR_INVALID_ARGUMENT:
            return "One or more values are invalid.";
        case PAYROLL_ERROR_DATABASE_FULL:
            return "The payroll database is full.";
        case PAYROLL_ERROR_DUPLICATE_ID:
            return "That employee ID already exists.";
        case PAYROLL_ERROR_NOT_FOUND:
            return "The requested employee record was not found.";
        case PAYROLL_ERROR_FILE_OPEN:
            return "The data file could not be opened.";
        case PAYROLL_ERROR_FILE_READ:
            return "The data file could not be read completely.";
        case PAYROLL_ERROR_FILE_WRITE:
            return "The data file could not be saved.";
        case PAYROLL_ERROR_INVALID_FILE:
            return "The selected file is not a valid payroll database.";
        default:
            return "An unknown error occurred.";
    }
}
