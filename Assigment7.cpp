// Program: EECS 348 Assignment 8 (GenAI #1: Claude solution)
// Description: C++ program that connects to a MySQL database, creates the
//   five Assignment 7 tables, and runs the twelve required SQL queries,
//   printing each result as a table.
// Inputs:
//   - Keyboard (stdin): MySQL host, username, password, and database name,
//     entered at the prompts when the program starts.
//   - No input files. The table definitions and rows for the five
//     Assignment 7 tables are built into the program.
// Outputs:
//   - Console (stdout): a connection message, then for each of the 12
//     queries its number, a description, and its results as a table.
//   - Side effect: creates and fills the five tables in the given database.
//   - Error messages on stderr if the connection or a query fails.
// Collaborators: None
// Other sources: Claude (Anthropic) generated this code.
//                MySQL C API documentation (dev.mysql.com)
// Author: Joseph Akins 
// Creation date: 12/01/2026
//
// Creates the five Assignment 7 tables (suffixed with 7 so they do not clash
// with the Lab 12 tables), then runs the twelve required queries and prints
// each query number, its description, and its results as a table.
//
// The program is built from objects: a connection object, a result-table
// object, table-definition objects, a schema-builder object, query objects,
// and a query-runner object. main() only wires them together.
//
// Uses the MySQL C API (mysql.h).
//
// Build (Linux / EECS cycle servers):
//   g++ -std=c++17 -o assignment8 Assigment7.cpp $(mysql_config --cflags --libs)
// Run:
//   ./assignment8
//   (you will be prompted for host, username, password and database)

#include <mysql.h>

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// ConnectionSettings: holds the login information for the MySQL server.
// ---------------------------------------------------------------------------
class ConnectionSettings {
public:
    std::string host = "mysql.eecs.ku.edu";
    std::string user;
    std::string password;
    std::string database;
    unsigned int port = 3306;

    // Ask the user for anything that was not filled in.
    void promptForMissing(std::istream& in, std::ostream& out) {
        std::string line;

        out << "MySQL host [" << host << "]: ";
        std::getline(in, line);
        if (!line.empty()) host = line;

        out << "MySQL username: ";
        std::getline(in, user);

        out << "MySQL password: ";
        std::getline(in, password);

        out << "Database name [" << user << "]: ";
        std::getline(in, line);
        database = line.empty() ? user : line;
    }
};

// ---------------------------------------------------------------------------
// ResultTable: the column names and rows returned by a SELECT, and the logic
// to print them as a bordered text table.
// ---------------------------------------------------------------------------
class ResultTable {
public:
    void addColumn(const std::string& name) { columns_.push_back(name); }
    void addRow(const std::vector<std::string>& row) { rows_.push_back(row); }

    void print(std::ostream& out) const {
        if (columns_.empty()) {
            out << "(no result set)\n";
            return;
        }

        std::vector<std::size_t> widths(columns_.size());
        for (std::size_t c = 0; c < columns_.size(); ++c) {
            widths[c] = columns_[c].size();
            for (const auto& row : rows_) {
                widths[c] = std::max(widths[c], row[c].size());
            }
        }

        printBorder(out, widths);
        printRow(out, columns_, widths);
        printBorder(out, widths);
        for (const auto& row : rows_) {
            printRow(out, row, widths);
        }
        printBorder(out, widths);
        out << rows_.size() << (rows_.size() == 1 ? " row" : " rows") << " in set\n";
    }

private:
    std::vector<std::string> columns_;
    std::vector<std::vector<std::string>> rows_;

    static void printBorder(std::ostream& out, const std::vector<std::size_t>& widths) {
        out << '+';
        for (std::size_t w : widths) out << std::string(w + 2, '-') << '+';
        out << '\n';
    }

    static void printRow(std::ostream& out, const std::vector<std::string>& cells,
                         const std::vector<std::size_t>& widths) {
        out << '|';
        for (std::size_t c = 0; c < cells.size(); ++c) {
            out << ' ' << std::left << std::setw(static_cast<int>(widths[c])) << cells[c] << " |";
        }
        out << '\n';
    }
};

// ---------------------------------------------------------------------------
// MySqlConnection: owns the MYSQL handle from the MySQL C API. It is opened in
// the constructor and closed automatically by unique_ptr, so it cannot leak.
// ---------------------------------------------------------------------------
class MySqlConnection {
public:
    explicit MySqlConnection(const ConnectionSettings& settings)
        : connection_(mysql_init(nullptr), &mysql_close) {
        if (!connection_) {
            throw std::runtime_error("mysql_init failed (out of memory)");
        }
        if (!mysql_real_connect(connection_.get(), settings.host.c_str(), settings.user.c_str(),
                                settings.password.c_str(), settings.database.c_str(),
                                settings.port, nullptr, 0)) {
            throw std::runtime_error(describe("Could not connect to MySQL"));
        }
    }

    MySqlConnection(const MySqlConnection&) = delete;
    MySqlConnection& operator=(const MySqlConnection&) = delete;

    // Run a statement that does not return rows (CREATE, INSERT, UPDATE, ...).
    void execute(const std::string& sql) {
        runQuery(sql);
        // Discard any result set so the connection stays in sync.
        MYSQL_RES* result = mysql_store_result(connection_.get());
        if (result) mysql_free_result(result);
    }

    // Run a SELECT and copy its rows into a ResultTable.
    ResultTable select(const std::string& sql) {
        runQuery(sql);

        std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(
            mysql_store_result(connection_.get()), &mysql_free_result);

        ResultTable table;
        if (!result) {
            if (mysql_field_count(connection_.get()) != 0) {
                throw std::runtime_error(describe("SQL error") + "\n  in statement: " + sql);
            }
            return table;  // statement returned no result set
        }

        unsigned int columnCount = mysql_num_fields(result.get());
        MYSQL_FIELD* fields = mysql_fetch_fields(result.get());
        for (unsigned int i = 0; i < columnCount; ++i) {
            table.addColumn(fields[i].name);
        }

        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result.get())) != nullptr) {
            unsigned long* lengths = mysql_fetch_lengths(result.get());
            std::vector<std::string> cells;
            for (unsigned int i = 0; i < columnCount; ++i) {
                cells.emplace_back(row[i] ? std::string(row[i], lengths[i]) : std::string("NULL"));
            }
            table.addRow(cells);
        }
        return table;
    }

private:
    std::unique_ptr<MYSQL, decltype(&mysql_close)> connection_;

    void runQuery(const std::string& sql) {
        if (mysql_real_query(connection_.get(), sql.c_str(),
                             static_cast<unsigned long>(sql.size())) != 0) {
            throw std::runtime_error(describe("SQL error") + "\n  in statement: " + sql);
        }
    }

    std::string describe(const std::string& prefix) const {
        return prefix + ": " + mysql_error(connection_.get()) + " (MySQL error code " +
               std::to_string(mysql_errno(connection_.get())) + ", SQLState " +
               mysql_sqlstate(connection_.get()) + ")";
    }
};

// ---------------------------------------------------------------------------
// TableDefinition: one table's CREATE statement and its INSERT statements.
// ---------------------------------------------------------------------------
class TableDefinition {
public:
    TableDefinition(std::string name, std::string createSql, std::vector<std::string> insertSql)
        : name_(std::move(name)), createSql_(std::move(createSql)), insertSql_(std::move(insertSql)) {}

    void build(MySqlConnection& db) const {
        db.execute("DROP TABLE IF EXISTS " + name_);
        db.execute(createSql_);
        for (const auto& insert : insertSql_) {
            db.execute(insert);
        }
    }

    const std::string& name() const { return name_; }
    std::size_t rowCount() const { return insertSql_.size(); }

private:
    std::string name_;
    std::string createSql_;
    std::vector<std::string> insertSql_;
};

// ---------------------------------------------------------------------------
// SchemaBuilder: knows the five Assignment 7 tables (renamed with a 7 suffix)
// and creates and fills all of them.
// ---------------------------------------------------------------------------
class SchemaBuilder {
public:
    SchemaBuilder() {
        tables_.emplace_back(
            "Course7",
            "CREATE TABLE Course7 (CourseNo CHAR(6), CrsDesc VARCHAR(50), CrsUnits INTEGER, PRIMARY KEY (CourseNo))",
            std::vector<std::string>{
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('FIN300', 'FUNDAMENTALS OF FINANCE', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('FIN450', 'PRINCIPLES OF INVESTMENTS', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('FIN480', 'CORPORATE FINANCE', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('IS320', 'FUNDAMENTALS OF BUSINESS PROGRAMMING', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('IS460', 'SYSTEMS ANALYSIS', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('IS470', 'BUSINESS DATA COMMUNICATIONS', 4)",
                "INSERT INTO Course7 (CourseNo, CrsDesc, CrsUnits) VALUES ('IS480', 'FUNDAMENTALS OF DATABASE MANAGEMENT', 4)"
            });
        tables_.emplace_back(
            "Enrollment7",
            "CREATE TABLE Enrollment7 (OfferNo INTEGER, StdNo CHAR(11), EnrGrade DECIMAL(3,2), PRIMARY KEY (OfferNo, StdNo))",
            std::vector<std::string>{
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '123-45-6789', 3.30)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '234-56-7890', 3.50)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '345-67-8901', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '456-78-9012', 3.10)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '567-89-0123', 3.80)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1234, '678-90-1234', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '123-45-6789', 3.50)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '124-56-7890', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '789-01-2345', 3.50)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '876-54-3210', 3.10)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '890-12-3456', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (4321, '901-23-4567', 3.10)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5555, '123-45-6789', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5555, '124-56-7890', 2.70)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5678, '123-45-6789', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5678, '234-56-7890', 2.80)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5678, '345-67-8901', 3.30)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5678, '456-78-9012', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5678, '567-89-0123', 2.60)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '123-45-6789', 2.00)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '124-56-7890', 3.70)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '678-90-1234', 3.30)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '789-01-2345', 3.80)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '890-12-3456', 2.90)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (5679, '901-23-4567', 3.10)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (6666, '234-56-7890', 3.10)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (6666, '567-89-0123', 3.60)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (7777, '876-54-3210', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (7777, '890-12-3456', 3.70)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (7777, '901-23-4567', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '124-56-7890', 3.50)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '234-56-7890', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '345-67-8901', 3.20)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '456-78-9012', 3.40)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '567-89-0123', 2.60)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '678-90-1234', 3.30)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (9876, '901-23-4567', 4.00)",
                "INSERT INTO Enrollment7 (OfferNO, StdNo, EnrGrade) VALUES (1111, '901-23-4567', 0.00)"
            });
        tables_.emplace_back(
            "Faculty7",
            "CREATE TABLE Faculty7 (FacNo CHAR(11), FacFirstName VARCHAR(30), FacLastName VARCHAR(30), FacCity VARCHAR(30),FacState CHAR(2), FacDept CHAR(10), FacRank CHAR(4), FacSalary DECIMAL(10,2), FacSupervisor CHAR(11), FacHireDate DATE, FacZipCode CHAR(10), PRIMARY KEY (FacNo))",
            std::vector<std::string>{
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('543-21-0987', 'VICTORIA', 'EMMANUEL', 'BOTHELL', 'WA', 'MS','PROF', 120000.0, NULL, '2008-04-15', '98011-2242')",
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('765-43-2109', 'NICKI', 'MACON', 'BELLEVUE', 'WA', 'FIN', 'PROF', 65000.00, NULL, '2009-04-11', '98015-9945')",
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('654-32-1098', 'LEONARD', 'FIBON', 'SEATTLE', 'WA', 'MS', 'ASSC', 70000.00, '543-21-0987', '2006-05-01', '98121-0094')",
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('098-76-5432', 'LEONARD', 'VINCE', 'SEATTLE', 'WA', 'MS', 'ASST', 35000.00, '654-32-1098', '2007-04-10', '98111-9921')",
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('876-54-3210', 'CRISTOPHER', 'COLAN', 'SEATTLE', 'WA', 'MS', 'ASST', 40000.00, '654-32-1098', '2011-03-01', '98114-1332')",
                "INSERT INTO Faculty7 (FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode) VALUES ('987-65-4321', 'JULIA', 'MILLS', 'SEATTLE', 'WA', 'FIN', 'ASSC', 75000.00, '765-43-2109', '2012-03-15', '98114-9954')"
            });
        tables_.emplace_back(
            "Offering7",
            "CREATE TABLE Offering7 (OfferNo INTEGER, CourseNo CHAR(6), OffTerm CHAR(6), OffYear INTEGER, OffLocation VARCHAR(30), OffTime VARCHAR(10), FacNo CHAR(11), OffDays CHAR(6) DEFAULT 'MW', PRIMARY KEY (OfferNo))",
            std::vector<std::string>{
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (1111, 'IS320', 'SUMMER', 2020, 'BLM302', '10:30:00', NULL, 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (1234, 'IS320', 'FALL', 2019, 'BLM302', '10:30:00', '098-76-5432', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (2222, 'IS460', 'SUMMER', 2019, 'BLM412', '13:30:00', NULL, 'TTH')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (3333, 'IS320', 'SPRING', 2020, 'BLM214', '08:30:00', '098-76-5432', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (4321, 'IS320', 'FALL', 2019, 'BLM214', '15:30:00', '098-76-5432', 'TTH')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (4444, 'IS320', 'WINTER', 2020, 'BLM302', '15:30:00', '543-21-0987', 'TTH')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (5555, 'FIN300', 'WINTER', 2020, 'BLM207', '08:30:00', '765-43-2109', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (5678, 'IS480', 'WINTER', 2020, 'BLM302', '10:30:00', '987-65-4321', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (5679, 'IS480', 'SPRING', 2020, 'BLM412', '15:30:00', '876-54-3210', 'TTH')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (6666, 'FIN450', 'WINTER', 2020, 'BLM212', '10:30:00', '987-65-4321', 'TTH')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (7777, 'FIN480', 'SPRING', 2020, 'BLM305', '13:30:00', '765-43-2109', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (8888, 'IS320', 'SUMMER', 2020, 'BLM405', '13:30:00', '654-32-1098', 'MW')",
                "INSERT INTO Offering7 (OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays) VALUES (9876, 'IS460', 'SPRING', 2020, 'BLM307', '13:30:00', '654-32-1098', 'TTH')"
            });
        tables_.emplace_back(
            "Student7",
            "CREATE TABLE Student7 (StdNo CHAR(11), StdFirstName VARCHAR(50), StdLastName VARCHAR(50), StdCity VARCHAR(50), StdState CHAR(2), StdZip CHAR(10), StdMajor CHAR(6), StdClass CHAR(6), StdGPA DECIMAL(3,2) DEFAULT 0, PRIMARY KEY (StdNo))",
            std::vector<std::string>{
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('123-45-6789', 'HOMER', 'WELLS', 'SEATTLE', 'WA', 'IS', 'FR', 3.00, '98121-1111')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('124-56-7890', 'BOB', 'NORBERT', 'BOTHELL', 'WA', 'FIN', 'JR', 2.70, '98011-2121')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('234-56-7890', 'CANDY', 'KENDALL', 'TACOMA', 'WA', 'ACCT', 'JR', 3.50, '99042-3321')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('345-67-8901', 'WALLY', 'KENDALL', 'SEATTLE', 'WA', 'IS', 'SR', 2.80, '98123-1141')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('456-78-9012', 'JOE', 'ESTRADA', 'SEATTLE', 'WA', 'FIN', 'SR', 3.20, '98121-2333')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('567-89-0123', 'MARIAH', 'DODGE', 'SEATTLE', 'WA', 'IS', 'JR', 3.60, '98114-0021')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('678-90-1234', 'TESS', 'DODGE', 'REDMOND', 'WA', 'ACCT', 'SO', 3.30, '98116-2344')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('789-01-2345', 'ROBERTO', 'MORALES', 'SEATTLE', 'WA', 'FIN', 'JR', 2.50, '98121-2212')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('876-54-3210', 'CRISTOPHER', 'COLAN', 'SEATTLE', 'WA', 'IS', 'SR', 4.00, '98114-1332')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('890-12-3456', 'LUKE', 'BRAZZI', 'SEATTLE', 'WA', 'IS', 'SR', 2.20, '98116-0021')",
                "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES ('901-23-4567', 'WILLIAM', 'PILGRIM', 'BOTHELL', 'WA', 'IS', 'SO', 3.80, '98113-1885')"
            });
    }

    void build(MySqlConnection& db, std::ostream& out) const {
        out << "Creating tables...\n";
        for (const auto& table : tables_) {
            table.build(db);
            out << "  " << table.name() << " created with " << table.rowCount() << " rows\n";
        }
        out << '\n';
    }

private:
    std::vector<TableDefinition> tables_;
};

// ---------------------------------------------------------------------------
// Query: one numbered assignment question. It may run setup statements
// (INSERT / UPDATE) before the SELECT whose result is displayed.
// ---------------------------------------------------------------------------
class Query {
public:
    Query(int number, std::string description, std::string selectSql,
          std::vector<std::string> setupSql = {})
        : number_(number),
          description_(std::move(description)),
          selectSql_(std::move(selectSql)),
          setupSql_(std::move(setupSql)) {}

    void run(MySqlConnection& db, std::ostream& out) const {
        out << number_ << ". " << description_ << '\n';
        for (const auto& statement : setupSql_) {
            db.execute(statement);
        }
        db.select(selectSql_).print(out);
        out << '\n';
    }

private:
    int number_;
    std::string description_;
    std::string selectSql_;
    std::vector<std::string> setupSql_;
};

// ---------------------------------------------------------------------------
// QueryRunner: holds the twelve assignment queries and runs them in order.
// ---------------------------------------------------------------------------
class QueryRunner {
public:
    QueryRunner() {
        queries_.emplace_back(1,
            "Retrieve all student information for those whose major is 'IS' from the Student table.",
            "SELECT * FROM Student7 WHERE StdMajor = 'IS'");

        queries_.emplace_back(2,
            "Retrieve the student numbers (StdNo) of students who have enrolled in more than two "
            "courses from the Enrollment table.",
            "SELECT StdNo FROM Enrollment7 GROUP BY StdNo HAVING COUNT(*) > 2 ORDER BY StdNo");

        queries_.emplace_back(3,
            "List the first and last names of all professors from the Faculty table who have been "
            "employed for more than 15 years as of 2025, including those hired in 2010 or earlier.",
            "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE YEAR(FacHireDate) <= 2010");

        queries_.emplace_back(4,
            "Retrieve all course numbers from the Offering table that were offered in Summer 2020.",
            "SELECT DISTINCT CourseNo FROM Offering7 WHERE OffTerm = 'SUMMER' AND OffYear = 2020");

        queries_.emplace_back(5,
            "List the first and last names of all professors from the Faculty table who live in "
            "Zip code 98114.",
            "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE FacZipCode LIKE '98114%'");

        queries_.emplace_back(6,
            "Retrieve the second-highest GPA from the Student table.",
            "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student7 "
            "WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student7)");

        queries_.emplace_back(7,
            "Retrieve the first and last names of individuals who appear in both the Student and "
            "Faculty tables.",
            "SELECT S.StdFirstName AS FirstName, S.StdLastName AS LastName "
            "FROM Student7 S INNER JOIN Faculty7 F "
            "ON S.StdFirstName = F.FacFirstName AND S.StdLastName = F.FacLastName");

        queries_.emplace_back(8,
            "Retrieve the student number (StdNo), first and last names, and the number of selected "
            "courses from the Student and Enrollment tables.",
            "SELECT S.StdNo, S.StdFirstName, S.StdLastName, COUNT(E.OfferNo) AS NumCourses "
            "FROM Student7 S LEFT JOIN Enrollment7 E ON S.StdNo = E.StdNo "
            "GROUP BY S.StdNo, S.StdFirstName, S.StdLastName ORDER BY S.StdNo");

        queries_.emplace_back(9,
            "Retrieve the first and last names of professors, along with their salaries, for the "
            "top three highest-paid professors from the Faculty table.",
            "SELECT FacFirstName, FacLastName, FacSalary FROM Faculty7 "
            "ORDER BY FacSalary DESC LIMIT 3");

        queries_.push_back(Query(10,
            "Insert a junior CS student named ALICE SMITH from TOPEKA, KS, Zip 66610-1234, with "
            "student number 888-88-8888 and a GPA of 3.85 into the Student table. Then display "
            "the updated table using SELECT * FROM Student.",
            "SELECT * FROM Student7",
            {"INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, "
             "StdMajor, StdClass, StdGPA) VALUES ('888-88-8888', 'ALICE', 'SMITH', 'TOPEKA', 'KS', "
             "'66610-1234', 'CS', 'JR', 3.85)"}));

        queries_.emplace_back(11,
            "Retrieve all student information from the Student table for students who do not have "
            "any enrollment records in the Enrollment table.",
            "SELECT * FROM Student7 S WHERE NOT EXISTS "
            "(SELECT 1 FROM Enrollment7 E WHERE E.StdNo = S.StdNo)");

        queries_.push_back(Query(12,
            "Student BOB NORBERT has moved to Overland Park, Kansas (KS). Update the StdCity and "
            "StdZip fields in the Student table to reflect this change, and then display the "
            "updated table using SELECT * FROM Student.",
            "SELECT * FROM Student7",
            {"UPDATE Student7 SET StdCity = 'OVERLAND PARK', StdState = 'KS', StdZip = '66210' "
             "WHERE StdFirstName = 'BOB' AND StdLastName = 'NORBERT'"}));
    }

    void runAll(MySqlConnection& db, std::ostream& out) const {
        for (const auto& query : queries_) {
            query.run(db, out);
        }
    }

private:
    std::vector<Query> queries_;
};

// ---------------------------------------------------------------------------
// Assignment8App: top-level object that ties everything together.
// ---------------------------------------------------------------------------
class Assignment8App {
public:
    int run() {
        try {
            ConnectionSettings settings;
            settings.promptForMissing(std::cin, std::cout);

            MySqlConnection db(settings);
            std::cout << "\nConnected to " << settings.host << " / " << settings.database << "\n\n";

            SchemaBuilder schema;
            schema.build(db, std::cout);

            QueryRunner runner;
            runner.runAll(db, std::cout);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }
};

int main() {
    Assignment8App app;
    return app.run();
}
