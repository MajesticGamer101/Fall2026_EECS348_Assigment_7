
// Assignment 7 - ChatGPT-generated solution

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <mysql.h>
#include <stdexcept>

using namespace std;

// Handles MySQL connection and query execution
class Database {
private:
    unique_ptr<MYSQL, decltype(&mysql_close)> connection{
        mysql_init(nullptr), mysql_close
    };

    void separator(const vector<size_t>& widths) {
        cout << '+';

        for (size_t w : widths) {
            cout << string(w + 2, '-') << '+';
        }

        cout << '\n';
    }

    void printRow(const vector<string>& row,
                  const vector<size_t>& widths) {
        cout << '|';

        for (size_t i = 0; i < row.size(); ++i) {
            cout << ' ' << left
                 << setw(static_cast<int>(widths[i]))
                 << row[i] << " |";
        }

        cout << '\n';
    }

public:
    Database(const string& host,
             const string& user,
             const string& password,
             const string& schema) {

        if (!connection) {
            throw runtime_error("mysql_init failed");
        }

        if (!mysql_real_connect(
                connection.get(),
                host.c_str(),
                user.c_str(),
                password.c_str(),
                schema.c_str(),
                0, nullptr, 0)) {

            throw runtime_error(mysql_error(connection.get()));
        }

        cout << "Connected to MySQL successfully.\n\n";
    }

    // Execute SQL statement
    void execute(const string& query) {
        if (mysql_query(connection.get(), query.c_str()) != 0) {
            throw runtime_error(mysql_error(connection.get()));
        }
    }

    // Execute SELECT and display results
    void displayResults(const string& query) {
        execute(query);

        unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(
            mysql_store_result(connection.get()),
            mysql_free_result
        );

        if (!result) {
            throw runtime_error(mysql_error(connection.get()));
        }

        unsigned int n = mysql_num_fields(result.get());
        MYSQL_FIELD* fields = mysql_fetch_fields(result.get());

        vector<string> headers;
        vector<size_t> widths;
        vector<vector<string>> rows;

        // Get column names
        for (unsigned int i = 0; i < n; ++i) {
            headers.push_back(fields[i].name);
            widths.push_back(headers.back().size());
        }

        // Get all rows
        MYSQL_ROW record;

        while ((record = mysql_fetch_row(result.get())) != nullptr) {
            vector<string> row;

            unsigned long* lengths =
                mysql_fetch_lengths(result.get());

            for (unsigned int i = 0; i < n; ++i) {
                string value = record[i]
                    ? string(record[i], lengths[i])
                    : "NULL";

                widths[i] = max(widths[i], value.size());
                row.push_back(value);
            }

            rows.push_back(row);
        }

        if (mysql_errno(connection.get())) {
            throw runtime_error(mysql_error(connection.get()));
        }

        // Display formatted table
        separator(widths);
        printRow(headers, widths);
        separator(widths);

        for (const auto& row : rows) {
            printRow(row, widths);
        }

        separator(widths);

        cout << rows.size() << " row(s) returned.\n\n";
    }
};


// Creates and populates the five tables
class TableManager {
private:
    Database& db;

public:
    explicit TableManager(Database& database) : db(database) {}

    void createTables() {

        // Reset Assignment 7 tables only
        db.execute("DROP TABLE IF EXISTS Enrollment7;");
        db.execute("DROP TABLE IF EXISTS Offering7;");
        db.execute("DROP TABLE IF EXISTS Faculty7;");
        db.execute("DROP TABLE IF EXISTS Student7;");
        db.execute("DROP TABLE IF EXISTS Course7;");

        // =========================================
        // Course Table
        // =========================================

        db.execute(R"SQL(
            CREATE TABLE Course7 (
                CourseNo CHAR(6),
                CrsDesc VARCHAR(50),
                CrsUnits INTEGER,
                PRIMARY KEY (CourseNo)
            );
        )SQL");

        db.execute(R"SQL(
            INSERT INTO Course7 VALUES
            ('FIN300', 'FUNDAMENTALS OF FINANCE', 4),
            ('FIN450', 'PRINCIPLES OF INVESTMENTS', 4),
            ('FIN480', 'CORPORATE FINANCE', 4),
            ('IS320', 'FUNDAMENTALS OF BUSINESS PROGRAMMING', 4),
            ('IS460', 'SYSTEMS ANALYSIS', 4),
            ('IS470', 'BUSINESS DATA COMMUNICATIONS', 4),
            ('IS480', 'FUNDAMENTALS OF DATABASE MANAGEMENT', 4);
        )SQL");

        // =========================================
        // Student Table
        // =========================================

        db.execute(R"SQL(
            CREATE TABLE Student7 (
                StdNo CHAR(11),
                StdFirstName VARCHAR(50),
                StdLastName VARCHAR(50),
                StdCity VARCHAR(50),
                StdState CHAR(2),
                StdZip CHAR(10),
                StdMajor CHAR(6),
                StdClass CHAR(6),
                StdGPA DECIMAL(3,2) DEFAULT 0,
                PRIMARY KEY (StdNo)
            );
        )SQL");

        db.execute(R"SQL(
            INSERT INTO Student7 VALUES
            ('123-45-6789', 'HOMER', 'WELLS',
             'SEATTLE', 'WA', '98121-1111', 'IS', 'FR', 3.00),

            ('124-56-7890', 'BOB', 'NORBERT',
             'BOTHELL', 'WA', '98011-2121', 'FIN', 'JR', 2.70),

            ('234-56-7890', 'CANDY', 'KENDALL',
             'TACOMA', 'WA', '99042-3321', 'ACCT', 'JR', 3.50),

            ('345-67-8901', 'WALLY', 'KENDALL',
             'SEATTLE', 'WA', '98123-1141', 'IS', 'SR', 2.80),

            ('456-78-9012', 'JOE', 'ESTRADA',
             'SEATTLE', 'WA', '98121-2333', 'FIN', 'SR', 3.20),

            ('567-89-0123', 'MARIAH', 'DODGE',
             'SEATTLE', 'WA', '98114-0021', 'IS', 'JR', 3.60),

            ('678-90-1234', 'TESS', 'DODGE',
             'REDMOND', 'WA', '98116-2344', 'ACCT', 'SO', 3.30),

            ('789-01-2345', 'ROBERTO', 'MORALES',
             'SEATTLE', 'WA', '98121-2212', 'FIN', 'JR', 2.50),

            ('876-54-3210', 'CRISTOPHER', 'COLAN',
             'SEATTLE', 'WA', '98114-1332', 'IS', 'SR', 4.00),

            ('890-12-3456', 'LUKE', 'BRAZZI',
             'SEATTLE', 'WA', '98116-0021', 'IS', 'SR', 2.20),

            ('901-23-4567', 'WILLIAM', 'PILGRIM',
             'BOTHELL', 'WA', '98113-1885', 'IS', 'SO', 3.80);
        )SQL");

        // =========================================
        // Faculty Table
        // =========================================

        db.execute(R"SQL(
            CREATE TABLE Faculty7 (
                FacNo CHAR(11),
                FacFirstName VARCHAR(30),
                FacLastName VARCHAR(30),
                FacCity VARCHAR(30),
                FacState CHAR(2),
                FacDept CHAR(10),
                FacRank CHAR(4),
                FacSalary DECIMAL(10,2),
                FacSupervisor CHAR(11),
                FacHireDate DATE,
                FacZipCode CHAR(10),
                PRIMARY KEY (FacNo)
            );
        )SQL");

        db.execute(R"SQL(
            INSERT INTO Faculty7 VALUES
            ('543-21-0987', 'VICTORIA', 'EMMANUEL',
             'BOTHELL', 'WA', 'MS', 'PROF', 120000.00,
             NULL, '2008-04-15', '98011-2242'),

            ('765-43-2109', 'NICKI', 'MACON',
             'BELLEVUE', 'WA', 'FIN', 'PROF', 65000.00,
             NULL, '2009-04-11', '98015-9945'),

            ('654-32-1098', 'LEONARD', 'FIBON',
             'SEATTLE', 'WA', 'MS', 'ASSC', 70000.00,
             '543-21-0987', '2006-05-01', '98121-0094'),

            ('098-76-5432', 'LEONARD', 'VINCE',
             'SEATTLE', 'WA', 'MS', 'ASST', 35000.00,
             '654-32-1098', '2007-04-10', '98111-9921'),

            ('876-54-3210', 'CRISTOPHER', 'COLAN',
             'SEATTLE', 'WA', 'MS', 'ASST', 40000.00,
             '654-32-1098', '2011-03-01', '98114-1332'),

            ('987-65-4321', 'JULIA', 'MILLS',
             'SEATTLE', 'WA', 'FIN', 'ASSC', 75000.00,
             '765-43-2109', '2012-03-15', '98114-9954');
        )SQL");

        // =========================================
        // Offering Table
        // =========================================

        db.execute(R"SQL(
            CREATE TABLE Offering7 (
                OfferNo INTEGER,
                CourseNo CHAR(6),
                OffTerm CHAR(6),
                OffYear INTEGER,
                OffLocation VARCHAR(30),
                OffTime VARCHAR(10),
                FacNo CHAR(11),
                OffDays CHAR(6) DEFAULT 'MW',
                PRIMARY KEY (OfferNo)
            );
        )SQL");

        db.execute(R"SQL(
            INSERT INTO Offering7 VALUES
            (1111, 'IS320', 'SUMMER', 2020,
             'BLM302', '10:30:00', NULL, 'MW'),

            (1234, 'IS320', 'FALL', 2019,
             'BLM302', '10:30:00', '098-76-5432', 'MW'),

            (2222, 'IS460', 'SUMMER', 2019,
             'BLM412', '13:30:00', NULL, 'TTH'),

            (3333, 'IS320', 'SPRING', 2020,
             'BLM214', '08:30:00', '098-76-5432', 'MW'),

            (4321, 'IS320', 'FALL', 2019,
             'BLM214', '15:30:00', '098-76-5432', 'TTH'),

            (4444, 'IS320', 'WINTER', 2020,
             'BLM302', '15:30:00', '543-21-0987', 'TTH'),

            (5555, 'FIN300', 'WINTER', 2020,
             'BLM207', '08:30:00', '765-43-2109', 'MW'),

            (5678, 'IS480', 'WINTER', 2020,
             'BLM302', '10:30:00', '987-65-4321', 'MW'),

            (5679, 'IS480', 'SPRING', 2020,
             'BLM412', '15:30:00', '876-54-3210', 'TTH'),

            (6666, 'FIN450', 'WINTER', 2020,
             'BLM212', '10:30:00', '987-65-4321', 'TTH'),

            (7777, 'FIN480', 'SPRING', 2020,
             'BLM305', '13:30:00', '765-43-2109', 'MW'),

            (8888, 'IS320', 'SUMMER', 2020,
             'BLM405', '13:30:00', '654-32-1098', 'MW'),

            (9876, 'IS460', 'SPRING', 2020,
             'BLM307', '13:30:00', '654-32-1098', 'TTH');
        )SQL");

        // =========================================
        // Enrollment Table
        // =========================================

        db.execute(R"SQL(
            CREATE TABLE Enrollment7 (
                OfferNo INTEGER,
                StdNo CHAR(11),
                EnrGrade DECIMAL(3,2),
                PRIMARY KEY (OfferNo, StdNo)
            );
        )SQL");

        db.execute(R"SQL(
            INSERT INTO Enrollment7 VALUES
            (1234, '123-45-6789', 3.30),
            (1234, '234-56-7890', 3.50),
            (1234, '345-67-8901', 3.20),
            (1234, '456-78-9012', 3.10),
            (1234, '567-89-0123', 3.80),
            (1234, '678-90-1234', 3.40),

            (4321, '123-45-6789', 3.50),
            (4321, '124-56-7890', 3.20),
            (4321, '789-01-2345', 3.50),
            (4321, '876-54-3210', 3.10),
            (4321, '890-12-3456', 3.40),
            (4321, '901-23-4567', 3.10),

            (5555, '123-45-6789', 3.20),
            (5555, '124-56-7890', 2.70),

            (5678, '123-45-6789', 3.20),
            (5678, '234-56-7890', 2.80),
            (5678, '345-67-8901', 3.30),
            (5678, '456-78-9012', 3.40),
            (5678, '567-89-0123', 2.60),

            (5679, '123-45-6789', 2.00),
            (5679, '124-56-7890', 3.70),
            (5679, '678-90-1234', 3.30),
            (5679, '789-01-2345', 3.80),
            (5679, '890-12-3456', 2.90),
            (5679, '901-23-4567', 3.10),

            (6666, '234-56-7890', 3.10),
            (6666, '567-89-0123', 3.60),

            (7777, '876-54-3210', 3.40),
            (7777, '890-12-3456', 3.70),
            (7777, '901-23-4567', 3.40),

            (9876, '124-56-7890', 3.50),
            (9876, '234-56-7890', 3.20),
            (9876, '345-67-8901', 3.20),
            (9876, '456-78-9012', 3.40),
            (9876, '567-89-0123', 2.60),
            (9876, '678-90-1234', 3.30),
            (9876, '901-23-4567', 4.00),

            (1111, '901-23-4567', 0.00);
        )SQL");

        cout << "All five tables created successfully.\n\n";
    }
};


// Executes all twelve assignment queries
class Assignment7 {
private:
    Database& db;

    void runQuery(int number,
                  const string& description,
                  const string& selectSQL,
                  const string& changeSQL = "") {

        cout << number << ". " << description << '\n';

        if (!changeSQL.empty()) {
            db.execute(changeSQL);
        }

        db.displayResults(selectSQL);
    }

public:
    explicit Assignment7(Database& database) : db(database) {}

    // Query 1
    void query1() {
        runQuery(
            1,
            "Retrieve all student information for IS majors.",
            R"SQL(
                SELECT *
                FROM Student7
                WHERE StdMajor = 'IS'
                ORDER BY StdNo;
            )SQL"
        );
    }

    // Query 2
    void query2() {
        runQuery(
            2,
            "Retrieve student numbers of students enrolled "
            "in more than two courses.",
            R"SQL(
                SELECT StdNo
                FROM Enrollment7
                GROUP BY StdNo
                HAVING COUNT(*) > 2
                ORDER BY StdNo;
            )SQL"
        );
    }

    // Query 3
    void query3() {
        runQuery(
            3,
            "List first and last names of professors hired "
            "in 2010 or earlier.",
            R"SQL(
                SELECT FacFirstName, FacLastName
                FROM Faculty7
                WHERE FacHireDate < '2011-01-01'
                ORDER BY FacNo;
            )SQL"
        );
    }

    // Query 4
    void query4() {
        runQuery(
            4,
            "Retrieve course numbers offered in Summer 2020.",
            R"SQL(
                SELECT DISTINCT CourseNo
                FROM Offering7
                WHERE OffTerm = 'SUMMER'
                AND OffYear = 2020
                ORDER BY CourseNo;
            )SQL"
        );
    }

    // Query 5
    void query5() {
        runQuery(
            5,
            "List first and last names of professors living "
            "in ZIP code 98114.",
            R"SQL(
                SELECT FacFirstName, FacLastName
                FROM Faculty7
                WHERE FacZipCode LIKE '98114%'
                ORDER BY FacNo;
            )SQL"
        );
    }

    // Query 6
    void query6() {
        runQuery(
            6,
            "Retrieve the second-highest GPA.",
            R"SQL(
                SELECT MAX(StdGPA) AS SecondHighestGPA
                FROM Student7
                WHERE StdGPA < (
                    SELECT MAX(StdGPA)
                    FROM Student7
                );
            )SQL"
        );
    }

    // Query 7
    void query7() {
        runQuery(
            7,
            "Retrieve first and last names of individuals "
            "appearing in both Student and Faculty.",
            R"SQL(
                SELECT S.StdFirstName, S.StdLastName
                FROM Student7 S
                INNER JOIN Faculty7 F
                ON S.StdNo = F.FacNo
                ORDER BY S.StdNo;
            )SQL"
        );
    }

    // Query 8
    void query8() {
        runQuery(
            8,
            "Retrieve student numbers, first and last names, "
            "and number of selected courses.",
            R"SQL(
                SELECT S.StdNo,
                       S.StdFirstName,
                       S.StdLastName,
                       COUNT(E.OfferNo) AS NumberOfCourses
                FROM Student7 S
                LEFT JOIN Enrollment7 E
                ON S.StdNo = E.StdNo
                GROUP BY S.StdNo,
                         S.StdFirstName,
                         S.StdLastName
                ORDER BY S.StdNo;
            )SQL"
        );
    }

    // Query 9
    void query9() {
        runQuery(
            9,
            "Retrieve first and last names and salaries "
            "of the three highest-paid professors.",
            R"SQL(
                SELECT FacFirstName,
                       FacLastName,
                       FacSalary
                FROM Faculty7
                ORDER BY FacSalary DESC, FacNo
                LIMIT 3;
            )SQL"
        );
    }

    // Query 10
    void query10() {
        runQuery(
            10,
            "Insert junior CS student ALICE SMITH "
            "and display the updated Student table.",

            "SELECT * FROM Student7 ORDER BY StdNo;",

            R"SQL(
                INSERT INTO Student7 (
                    StdNo,
                    StdFirstName,
                    StdLastName,
                    StdCity,
                    StdState,
                    StdZip,
                    StdMajor,
                    StdClass,
                    StdGPA
                )
                VALUES (
                    '888-88-8888',
                    'ALICE',
                    'SMITH',
                    'TOPEKA',
                    'KS',
                    '66610-1234',
                    'CS',
                    'JR',
                    3.85
                );
            )SQL"
        );
    }

    // Query 11
    void query11() {
        runQuery(
            11,
            "Retrieve all student information for students "
            "without enrollment records.",
            R"SQL(
                SELECT S.*
                FROM Student7 S
                WHERE NOT EXISTS (
                    SELECT 1
                    FROM Enrollment7 E
                    WHERE E.StdNo = S.StdNo
                )
                ORDER BY S.StdNo;
            )SQL"
        );
    }

    // Query 12
    void query12() {
        runQuery(
            12,
            "Update BOB NORBERT to Overland Park, KS, "
            "and display the updated Student table.",

            "SELECT * FROM Student7 ORDER BY StdNo;",

            R"SQL(
                UPDATE Student7
                SET StdCity = 'OVERLAND PARK',
                    StdState = 'KS',
                    StdZip = '66212'
                WHERE StdNo = '124-56-7890'
                AND StdFirstName = 'BOB'
                AND StdLastName = 'NORBERT';
            )SQL"
        );
    }

    // Run all queries in order
    void runAllQueries() {
        query1();
        query2();
        query3();
        query4();
        query5();
        query6();
        query7();
        query8();
        query9();
        query10();
        query11();
        query12();
    }
};


// Main program
int main() {
    try {
        string host;
        string user;
        string password;
        string schema;

        cout << "MySQL host (Enter for localhost): ";
        getline(cin, host);

        if (host.empty()) {
            host = "localhost";
        }

        cout << "MySQL username: ";
        getline(cin, user);

        cout << "MySQL password: ";
        getline(cin, password);

        cout << "Existing database name: ";
        getline(cin, schema);

        // Create database connection
        Database db(host, user, password, schema);

        // Create and populate tables
        TableManager tables(db);
        tables.createTables();

        // Execute all twelve queries
        Assignment7 assignment(db);
        assignment.runAllQueries();

        cout << "All queries completed successfully.\n";

    } catch (const exception& e) {
        cerr << "Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
