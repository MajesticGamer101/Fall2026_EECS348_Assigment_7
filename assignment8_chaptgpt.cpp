
#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>

#include <mysql_driver.h>
#include <mysql_connection.h>
#include <cppconn/statement.h>
#include <cppconn/resultset.h>
#include <cppconn/resultset_metadata.h>
#include <cppconn/exception.h>

using namespace std;

// Handles the MySQL database connection
class Database {
private:
    sql::mysql::MySQL_Driver* driver;
    unique_ptr<sql::Connection> connection;

public:
    Database(string host, string username,
             string password, string database) {

        driver = sql::mysql::get_mysql_driver_instance();

        connection.reset(
            driver->connect(host, username, password)
        );

        connection->setSchema(database);

        cout << "Connected to MySQL successfully.\n";
    }

    // Executes CREATE, INSERT, and UPDATE statements
    void execute(const string& query) {
        unique_ptr<sql::Statement> stmt(
            connection->createStatement()
        );

        stmt->execute(query);
    }

    // Executes SELECT statements and displays results
    void displayResults(const string& query) {
        unique_ptr<sql::Statement> stmt(
            connection->createStatement()
        );

        unique_ptr<sql::ResultSet> result(
            stmt->executeQuery(query)
        );

        sql::ResultSetMetaData* metadata =
            result->getMetaData();

        int columns = metadata->getColumnCount();

        vector<string> headers;
        vector<size_t> widths;
        vector<vector<string>> rows;

        // Retrieve column names
        for (int i = 1; i <= columns; i++) {
            string header =
                metadata->getColumnLabel(i).asStdString();

            headers.push_back(header);
            widths.push_back(header.length());
        }

        // Retrieve all rows and calculate column widths
        while (result->next()) {
            vector<string> row;

            for (int i = 1; i <= columns; i++) {
                string value;

                if (result->isNull(i)) {
                    value = "NULL";
                } else {
                    value = result->getString(i).asStdString();
                }

                row.push_back(value);

                if (value.length() > widths[i - 1]) {
                    widths[i - 1] = value.length();
                }
            }

            rows.push_back(row);
        }

        printSeparator(widths);
        printRow(headers, widths);
        printSeparator(widths);

        for (const auto& row : rows) {
            printRow(row, widths);
        }

        printSeparator(widths);

        cout << rows.size() << " row(s) returned.\n\n";
    }

private:
    void printSeparator(const vector<size_t>& widths) {
        cout << "+";

        for (size_t width : widths) {
            cout << string(width + 2, '-') << "+";
        }

        cout << endl;
    }

    void printRow(const vector<string>& row,
                  const vector<size_t>& widths) {

        cout << "|";

        for (size_t i = 0; i < row.size(); i++) {
            cout << " "
                 << left << setw(static_cast<int>(widths[i]))
                 << row[i] << " |";
        }

        cout << endl;
    }
};


// Creates and initializes the five assignment tables
class TableManager {
private:
    Database& db;

public:
    TableManager(Database& database) : db(database) {}

    void createTables(const string& filename) {
        ifstream file(filename);

        if (!file.is_open()) {
            throw runtime_error(
                "Unable to open SQL file: " + filename
            );
        }

        string line;
        string statement;
        char quote = '\0';
        bool escaped = false;

        // Read and execute SQL statements from the file
        while (getline(file, line)) {
            for (size_t i = 0; i < line.size(); i++) {
                char ch = line[i];

                // Skip single-line SQL comments
                if (quote == '\0' &&
                    ch == '-' &&
                    i + 1 < line.size() &&
                    line[i + 1] == '-') {
                    break;
                }

                if (quote == '\0' && ch == '#') {
                    break;
                }

                if (escaped) {
                    statement += ch;
                    escaped = false;
                    continue;
                }

                if (quote != '\0' && ch == '\\') {
                    statement += ch;
                    escaped = true;
                    continue;
                }

                if (ch == '\'' || ch == '"' || ch == '`') {
                    if (quote == '\0') {
                        quote = ch;
                    } else if (quote == ch) {
                        quote = '\0';
                    }
                }

                if (ch == ';' && quote == '\0') {
                    if (statement.find_first_not_of(
                            " \t\r\n") != string::npos) {
                        db.execute(statement);
                    }

                    statement.clear();
                } else {
                    statement += ch;
                }
            }

            statement += '\n';
        }

        if (statement.find_first_not_of(" \t\r\n")
            != string::npos) {
            db.execute(statement);
        }

        cout << "Assignment 7 tables initialized.\n\n";
    }
};


// Contains the SQL queries for Assignment 7
class Assignment7 {
private:
    Database& db;

    void runQuery(int number,
                  const string& description,
                  const string& query) {

        cout << number << ". " << description << endl;

        db.displayResults(query);
    }

public:
    Assignment7(Database& database) : db(database) {}

    void query1() {
        runQuery(
            1,
            "Retrieve all student information for IS majors.",
            "SELECT * FROM Student7 "
            "WHERE StdMajor = 'IS';"
        );
    }

    void query2() {
        runQuery(
            2,
            "Retrieve student numbers of students enrolled "
            "in more than two courses.",
            "SELECT StdNo FROM Enrollment7 "
            "GROUP BY StdNo "
            "HAVING COUNT(*) > 2;"
        );
    }

    void query3() {
        runQuery(
            3,
            "List professors hired in 2010 or earlier.",
            "SELECT FacFirstName, FacLastName "
            "FROM Faculty7 "
            "WHERE FacHireDate < '2011-01-01';"
        );
    }

    void query4() {
        runQuery(
            4,
            "Retrieve course numbers offered in Summer 2020.",
            "SELECT DISTINCT CourseNo FROM Offering7 "
            "WHERE OffTerm = 'SUMMER' "
            "AND OffYear = 2020;"
        );
    }

    void query5() {
        runQuery(
            5,
            "List professors who live in Zip code 98114.",
            "SELECT FacFirstName, FacLastName "
            "FROM Faculty7 "
            "WHERE LEFT(FacZipCode, 5) = '98114';"
        );
    }

    void query6() {
        runQuery(
            6,
            "Retrieve the second-highest student GPA.",
            "SELECT MAX(StdGPA) AS SecondHighestGPA "
            "FROM Student7 "
            "WHERE StdGPA < "
            "(SELECT MAX(StdGPA) FROM Student7);"
        );
    }

    void query7() {
        runQuery(
            7,
            "Retrieve the names of individuals appearing "
            "in both Student and Faculty.",
            "SELECT DISTINCT S.StdFirstName, S.StdLastName "
            "FROM Student7 S "
            "INNER JOIN Faculty7 F "
            "ON S.StdNo = F.FacNo;"
        );
    }

    void query8() {
        runQuery(
            8,
            "Retrieve student numbers, names, and "
            "number of selected courses.",
            "SELECT S.StdNo, S.StdFirstName, "
            "S.StdLastName, "
            "COUNT(E.StdNo) AS NumberOfCourses "
            "FROM Student7 S "
            "LEFT JOIN Enrollment7 E "
            "ON S.StdNo = E.StdNo "
            "GROUP BY S.StdNo, S.StdFirstName, "
            "S.StdLastName;"
        );
    }

    void query9() {
        runQuery(
            9,
            "Retrieve the three highest-paid professors.",
            "SELECT FacFirstName, FacLastName, FacSalary "
            "FROM Faculty7 "
            "ORDER BY FacSalary DESC, FacNo ASC "
            "LIMIT 3;"
        );
    }

    void query10() {
        cout << "10. Insert junior CS student ALICE SMITH "
             << "and display the updated Student table.\n";

        db.execute(
            "INSERT INTO Student7 "
            "(StdNo, StdFirstName, StdLastName, "
            "StdCity, StdState, StdZip, StdMajor, "
            "StdClass, StdGPA) "
            "VALUES "
            "('888-88-8888', 'ALICE', 'SMITH', "
            "'TOPEKA', 'KS', '66610-1234', "
            "'CS', 'JR', 3.85);"
        );

        db.displayResults("SELECT * FROM Student7;");
    }

    void query11() {
        runQuery(
            11,
            "Retrieve students who have no enrollment records.",
            "SELECT S.* FROM Student7 S "
            "WHERE NOT EXISTS ("
            "SELECT 1 FROM Enrollment7 E "
            "WHERE E.StdNo = S.StdNo);"
        );
    }

    void query12() {
        cout << "12. Update BOB NORBERT's city and Zip code "
             << "and display the updated Student table.\n";

        db.execute(
            "UPDATE Student7 "
            "SET StdCity = 'OVERLAND PARK', "
            "StdZip = '66212' "
            "WHERE StdFirstName = 'BOB' "
            "AND StdLastName = 'NORBERT' "
            "AND StdState = 'KS';"
        );

        db.displayResults("SELECT * FROM Student7;");
    }

    // Execute all twelve queries in order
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
        string host = "tcp://127.0.0.1:3306";
        string username = "root";
        string password;
        string database = "school";

        cout << "Enter MySQL password: ";
        getline(cin, password);

        // Create database object
        Database db(host, username, password, database);

        // Create and populate assignment tables
        TableManager tables(db);
        tables.createTables("Assignment7Tables.sql");

        // Execute all assignment queries
        Assignment7 assignment(db);
        assignment.runAllQueries();

        cout << "All queries completed successfully.\n";

    } catch (const sql::SQLException& e) {
        cerr << "MySQL Error: " << e.what() << endl;
        cerr << "Error Code: " << e.getErrorCode() << endl;
        return 1;

    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }

    return 0;
}
