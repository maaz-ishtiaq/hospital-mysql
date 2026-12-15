#include <httplib.h>
#include <mysql.h>
#include <nlohmann/json.hpp>

#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using json = nlohmann::json;

bool addPatientToSystem(const string& name, int age, const string& gender,
                        const string& phone, const string& disease,
                        const string& bloodGroup, const string& address,
                        unsigned long long& id, string& error);
bool deletePatientFromSystem(int id, string& error);
bool addDoctorToSystem(const string& name, int age, const string& phone,
                       const string& specialization, double fee,
                       unsigned long long& id, string& error);
bool addAppointmentToSystem(int patientId, int doctorId, const string& date,
                            const string& time, unsigned long long& id,
                            string& error);
bool addBillToSystem(int patientId, int doctorId, double testCharges,
                     double medicineCharges, unsigned long long& id,
                     string& error);
bool addBedToSystem(const string& ward, const string& bedNumber,
                    unsigned long long& id, string& error);
bool assignBedInSystem(int bedId, int patientId, string& error);
bool releaseBedInSystem(int bedId, string& error);
bool dischargePatientInSystem(int patientId, string& error);
bool getPatientsFromDatabase(json& output, string& error);
bool getDoctorsFromDatabase(json& output, string& error);
bool getAppointmentsFromDatabase(json& output, string& error);
bool getBillsFromDatabase(json& output, string& error);
bool getBedsFromDatabase(json& output, string& error);
bool getDashboardFromDatabase(json& output, string& error);

namespace
{
    const char* env(const char* name, const char* fallback)
    {
        const char* value = std::getenv(name);
        return value != nullptr && value[0] != '\0' ? value : fallback;
    }

    std::string quote(MYSQL* connection, const std::string& value)
    {
        std::string escaped(value.size() * 2 + 1, '\0');
        unsigned long size = mysql_real_escape_string(
            connection, escaped.data(), value.c_str(),
            static_cast<unsigned long>(value.size()));
        escaped.resize(size);
        return "'" + escaped + "'";
    }

    class Database
    {
    public:
        ~Database()
        {
            if (connection_)
            {
                mysql_close(connection_);
            }
        }

        bool connect(std::string& error)
        {
            const char* password = std::getenv("HOSPITAL_DB_PASSWORD");
            if (!password || password[0] == '\0')
            {
                error = "Set HOSPITAL_DB_PASSWORD.";
                return false;
            }

            connection_ = mysql_init(nullptr);
            if (!connection_)
            {
                error = "MySQL initialization failed.";
                return false;
            }

            unsigned int port = 3306;
            const char* portText = env("HOSPITAL_DB_PORT", "3306");
            char* end = nullptr;
            unsigned long parsed = std::strtoul(portText, &end, 10);
            if (!end || end == portText || *end != '\0' || parsed > 65535)
            {
                error = "Invalid HOSPITAL_DB_PORT.";
                return false;
            }
            port = static_cast<unsigned int>(parsed);

            mysql_options(connection_, MYSQL_SET_CHARSET_NAME, "utf8mb4");
            if (!mysql_real_connect(connection_,
                                    env("HOSPITAL_DB_HOST", "localhost"),
                                    env("HOSPITAL_DB_USER", "root"),
                                    password, nullptr, port, nullptr, 0))
            {
                error = mysql_error(connection_);
                return false;
            }

            dbName_ = env("HOSPITAL_DB_NAME", "hospital_management");
            if (dbName_.find('`') != std::string::npos)
            {
                error = "Invalid HOSPITAL_DB_NAME.";
                return false;
            }

            if (!query("CREATE DATABASE IF NOT EXISTS `" + dbName_ +
                       "` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci", error))
            {
                return false;
            }
            if (mysql_select_db(connection_, dbName_.c_str()) != 0)
            {
                error = mysql_error(connection_);
                return false;
            }

            const char* tables[] = {
                "CREATE TABLE IF NOT EXISTS patients("
                "patient_id INT AUTO_INCREMENT PRIMARY KEY,"
                "full_name VARCHAR(100) NOT NULL,"
                "name VARCHAR(100), age INT, phone VARCHAR(30) NOT NULL,"
                "gender VARCHAR(20), disease VARCHAR(150), blood_group VARCHAR(10),"
                "address VARCHAR(255), created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP)",

                "CREATE TABLE IF NOT EXISTS doctors("
                "doctor_id INT AUTO_INCREMENT PRIMARY KEY,"
                "name VARCHAR(100) NOT NULL, age INT NOT NULL,"
                "phone VARCHAR(30) NOT NULL, specialization VARCHAR(100) NOT NULL,"
                "fee DECIMAL(10,2) NOT NULL)",

                "CREATE TABLE IF NOT EXISTS appointments("
                "appointment_id INT AUTO_INCREMENT PRIMARY KEY,"
                "patient_id INT NOT NULL, doctor_id INT NOT NULL,"
                "appointment_date DATE NOT NULL, appointment_time TIME NOT NULL,"
                "status VARCHAR(30) NOT NULL DEFAULT 'Scheduled')",

                "CREATE TABLE IF NOT EXISTS bills("
                "bill_id INT AUTO_INCREMENT PRIMARY KEY,"
                "patient_id INT NOT NULL, doctor_id INT NULL,"
                "doctor_fee DECIMAL(10,2) NOT NULL,"
                "test_charges DECIMAL(10,2) NOT NULL,"
                "medicine_charges DECIMAL(10,2) NOT NULL,"
                "total DECIMAL(10,2) NOT NULL, bill_date DATE NOT NULL)",

                "CREATE TABLE IF NOT EXISTS beds("
                "bed_id INT AUTO_INCREMENT PRIMARY KEY,"
                "ward VARCHAR(60) NOT NULL, bed_number VARCHAR(30) NOT NULL,"
                "status VARCHAR(20) NOT NULL DEFAULT 'Available',"
                "patient_id INT NULL,"
                "UNIQUE KEY unique_bed(ward,bed_number))"
            };

            for (const char* table : tables)
            {
                if (!query(table, error))
                {
                    return false;
                }
            }

            if (!ensurePatientColumns(error))
            {
                return false;
            }
            if (!ensureBillColumns(error))
            {
                return false;
            }
            return true;
        }

        bool addPatient(const string& name, int age, const string& gender,
                        const string& phone, const string& disease,
                        const string& bloodGroup, const string& address,
                        unsigned long long& id, string& error)
        {
            if (name.empty() || phone.empty())
            {
                error = "Name and phone are required.";
                return false;
            }

            std::string sql =
                "INSERT INTO patients(full_name,age,phone,gender,disease,blood_group,address)"
                " VALUES(" + quote(connection_, name) + "," + std::to_string(age) + "," +
                quote(connection_, phone) + "," +
                quote(connection_, gender) + "," +
                quote(connection_, disease) + "," +
                quote(connection_, bloodGroup) + "," +
                quote(connection_, address) + ")";
            if (!query(sql, error))
            {
                return false;
            }
            id = mysql_insert_id(connection_);
            return true;
        }

        bool getPatients(json& output, std::string& error)
        {
            return fetchArray(
                "SELECT patient_id,full_name,age,gender,phone,disease,blood_group,address "
                "FROM patients ORDER BY patient_id",
                {"patient_id","full_name","age","gender","phone","disease","blood_group","address"},
                output, error);
        }

        bool deletePatient(int id, std::string& error)
        {
            return query("DELETE FROM patients WHERE patient_id=" + std::to_string(id), error);
        }

        bool addDoctor(const string& name, int age, const string& phone,
                       const string& specialization, double fee,
                       unsigned long long& id, string& error)
        {
            if (name.empty() || specialization.empty())
            {
                error = "Name and specialization are required.";
                return false;
            }
            std::string sql =
                "INSERT INTO doctors(name,age,phone,specialization,fee) VALUES(" +
                quote(connection_, name) + "," + std::to_string(age) + "," +
                quote(connection_, phone) + "," + quote(connection_, specialization) + "," +
                std::to_string(fee) + ")";
            if (!query(sql, error)) return false;
            id = mysql_insert_id(connection_);
            return true;
        }

        bool getDoctors(json& output, std::string& error)
        {
            return fetchArray(
                "SELECT doctor_id,name,age,phone,specialization,fee FROM doctors ORDER BY doctor_id",
                {"doctor_id","name","age","phone","specialization","fee"},
                output, error);
        }

        bool addAppointment(int patientId, int doctorId, const string& date,
                            string time, unsigned long long& id, string& error)
        {
            if (!exists("patients", "patient_id", patientId) ||
                !exists("doctors", "doctor_id", doctorId))
            {
                error = "Valid patient and doctor IDs are required.";
                return false;
            }
            if (date.empty() || time.empty())
            {
                error = "Date and time are required.";
                return false;
            }
            if (time.size() == 5) time += ":00";
            std::string sql =
                "INSERT INTO appointments(patient_id,doctor_id,appointment_date,appointment_time,status)"
                " VALUES(" + std::to_string(patientId) + "," + std::to_string(doctorId) + "," +
                quote(connection_, date) + "," + quote(connection_, time) + ",'Scheduled')";
            if (!query(sql, error)) return false;
            id = mysql_insert_id(connection_);
            return true;
        }

        bool getAppointments(json& output, std::string& error)
        {
            return fetchArray(
                "SELECT a.appointment_id,a.patient_id,p.full_name,a.doctor_id,d.name,"
                "a.appointment_date,a.appointment_time,a.status "
                "FROM appointments a JOIN patients p ON p.patient_id=a.patient_id "
                "JOIN doctors d ON d.doctor_id=a.doctor_id "
                "ORDER BY a.appointment_date DESC,a.appointment_time DESC",
                {"appointment_id","patient_id","patient_name","doctor_id","doctor_name","date","time","status"},
                output, error);
        }

        bool addBill(int patientId, int doctorId, double test, double medicine,
                     unsigned long long& id, string& error)
        {
            if (!exists("patients", "patient_id", patientId))
            {
                error = "Valid patient ID is required.";
                return false;
            }
            if (!exists("doctors", "doctor_id", doctorId))
            {
                error = "Valid doctor ID is required.";
                return false;
            }
            std::string sql =
                "INSERT INTO bills(patient_id,doctor_id,doctor_fee,test_charges,"
                "medicine_charges,total,bill_date) "
                "SELECT p.patient_id,d.doctor_id,d.fee," +
                std::to_string(test) + "," + std::to_string(medicine) + ","
                "d.fee+" + std::to_string(test) + "+" +
                std::to_string(medicine) + ",CURDATE() "
                "FROM patients p JOIN doctors d ON d.doctor_id=" +
                std::to_string(doctorId) + " WHERE p.patient_id=" +
                std::to_string(patientId);
            if (!query(sql, error)) return false;
            id = mysql_insert_id(connection_);
            return true;
        }

        bool getBills(json& output, std::string& error)
        {
            return fetchArray(
                "SELECT b.bill_id,b.patient_id,COALESCE(p.full_name,'Patient record unavailable'),"
                "b.doctor_id,COALESCE(d.name,'Doctor unavailable'),b.doctor_fee,b.test_charges,"
                "b.medicine_charges,b.total,b.bill_date FROM bills b "
                "LEFT JOIN patients p ON p.patient_id=b.patient_id "
                "LEFT JOIN doctors d ON d.doctor_id=b.doctor_id "
                "ORDER BY b.bill_id DESC",
                {"bill_id","patient_id","patient_name","doctor_id","doctor_name",
                 "doctor_fee","test_charges",
                 "medicine_charges","total","date"}, output, error);
        }

        bool addBed(const string& ward, const string& bedNumber,
                    unsigned long long& id, string& error)
        {
            if (ward.empty() || bedNumber.empty())
            {
                error = "Ward and bed number are required.";
                return false;
            }
            std::string sql =
                "INSERT INTO beds(ward,bed_number,status,patient_id) VALUES(" +
                quote(connection_, ward) + "," + quote(connection_, bedNumber) +
                ", 'Available',NULL)";
            if (!query(sql, error)) return false;
            id = mysql_insert_id(connection_);
            return true;
        }

        bool getBeds(json& output, std::string& error)
        {
            return fetchArray(
                "SELECT b.bed_id,b.ward,b.bed_number,b.status,b.patient_id,"
                "COALESCE(p.full_name,'') FROM beds b LEFT JOIN patients p "
                "ON p.patient_id=b.patient_id ORDER BY b.ward,b.bed_number",
                {"bed_id","ward","bed_number","status","patient_id","patient_name"},
                output, error);
        }

        bool assignBed(int bedId, int patientId, std::string& error)
        {
            if (!exists("patients", "patient_id", patientId))
            {
                error = "Invalid patient ID.";
                return false;
            }
            return query(
                "UPDATE beds SET status='Occupied',patient_id=" + std::to_string(patientId) +
                " WHERE bed_id=" + std::to_string(bedId) +
                " AND status='Available' AND patient_id IS NULL", error);
        }

        bool releaseBed(int bedId, std::string& error)
        {
            return query(
                "UPDATE beds SET status='Available',patient_id=NULL "
                "WHERE bed_id=" + std::to_string(bedId), error);
        }

        bool discharge(int patientId, std::string& error)
        {
            if (!exists("patients", "patient_id", patientId))
            {
                error = "Invalid patient ID.";
                return false;
            }
            return query(
                "UPDATE beds SET status='Available',patient_id=NULL "
                "WHERE patient_id=" + std::to_string(patientId), error);
        }

        bool getDashboard(json& output, std::string& error)
        {
            const char* sql =
                "SELECT "
                "(SELECT COUNT(*) FROM patients),"
                "(SELECT COUNT(*) FROM doctors),"
                "(SELECT COUNT(*) FROM appointments),"
                "(SELECT COUNT(*) FROM appointments WHERE appointment_date=CURDATE()),"
                "(SELECT COUNT(*) FROM bills),"
                "(SELECT COALESCE(SUM(total),0) FROM bills),"
                "(SELECT COUNT(*) FROM beds WHERE status='Available'),"
                "(SELECT COUNT(*) FROM beds WHERE status='Occupied')";
            if (mysql_query(connection_, sql) != 0)
            {
                error = mysql_error(connection_);
                return false;
            }
            MYSQL_RES* result = mysql_store_result(connection_);
            if (!result)
            {
                error = mysql_error(connection_);
                return false;
            }
            MYSQL_ROW row = mysql_fetch_row(result);
            if (!row)
            {
                mysql_free_result(result);
                error = "Unable to calculate dashboard.";
                return false;
            }
            const char* names[] = {
                "total_patients","total_doctors","total_appointments","todays_appointments",
                "total_bills","total_revenue","available_beds","occupied_beds"
            };
            output = json::object();
            for (int i = 0; i < 8; ++i)
            {
                output[names[i]] = std::stoll(row[i] ? row[i] : "0");
            }
            mysql_free_result(result);
            return true;
        }

    private:
        bool query(const std::string& sql, std::string& error)
        {
            if (mysql_query(connection_, sql.c_str()) != 0)
            {
                error = mysql_error(connection_);
                return false;
            }
            return true;
        }

        bool exists(const char* table, const char* idColumn, int id)
        {
            std::string sql = "SELECT " + std::string(idColumn) + " FROM " +
                              table + " WHERE " + idColumn + "=" + std::to_string(id) +
                              " LIMIT 1";
            if (mysql_query(connection_, sql.c_str()) != 0) return false;
            MYSQL_RES* result = mysql_store_result(connection_);
            if (!result) return false;
            bool found = mysql_num_rows(result) > 0;
            mysql_free_result(result);
            return found;
        }

        bool fetchArray(const std::string& sql,
                        const std::vector<std::string>& names,
                        json& output, std::string& error)
        {
            if (mysql_query(connection_, sql.c_str()) != 0)
            {
                error = mysql_error(connection_);
                return false;
            }
            MYSQL_RES* result = mysql_store_result(connection_);
            if (!result)
            {
                error = mysql_error(connection_);
                return false;
            }
            output = json::array();
            MYSQL_ROW row;
            unsigned int columns = mysql_num_fields(result);
            while ((row = mysql_fetch_row(result)) != nullptr)
            {
                json item = json::object();
                unsigned long* lengths = mysql_fetch_lengths(result);
                for (unsigned int i = 0; i < columns && i < names.size(); ++i)
                {
                    if (!row[i])
                    {
                        item[names[i]] = nullptr;
                    }
                    else
                    {
                        std::string value(row[i], lengths[i]);
                        item[names[i]] = value;
                    }
                }
                output.push_back(item);
            }
            mysql_free_result(result);
            return true;
        }

        bool ensurePatientColumns(std::string& error)
        {
            const char* columns[][2] = {
                {"name", "VARCHAR(100)"},
                {"age", "INT"},
                {"disease", "VARCHAR(150)"},
                {"blood_group", "VARCHAR(10)"}
            };
            for (const auto& column : columns)
            {
                const std::string checkSql =
                    "SHOW COLUMNS FROM patients LIKE '" + std::string(column[0]) + "'";
                if (mysql_query(connection_, checkSql.c_str()) != 0)
                {
                    error = mysql_error(connection_);
                    return false;
                }

                MYSQL_RES* result = mysql_store_result(connection_);
                if (!result)
                {
                    error = mysql_error(connection_);
                    return false;
                }

                const bool exists = mysql_num_rows(result) > 0;
                mysql_free_result(result);
                if (exists)
                {
                    continue;
                }

                const std::string alterSql =
                    "ALTER TABLE patients ADD COLUMN " + std::string(column[0]) +
                    " " + column[1];
                if (mysql_query(connection_, alterSql.c_str()) != 0)
                {
                    error = mysql_error(connection_);
                    return false;
                }
            }
            return true;
        }

        bool ensureBillColumns(std::string& error)
        {
            if (mysql_query(connection_,
                            "SHOW COLUMNS FROM bills LIKE 'doctor_id'") != 0)
            {
                error = mysql_error(connection_);
                return false;
            }

            MYSQL_RES* result = mysql_store_result(connection_);
            if (!result)
            {
                error = mysql_error(connection_);
                return false;
            }

            const bool exists = mysql_num_rows(result) > 0;
            mysql_free_result(result);
            if (exists)
            {
                return true;
            }

            if (mysql_query(connection_,
                            "ALTER TABLE bills ADD COLUMN doctor_id INT NULL") != 0)
            {
                error = mysql_error(connection_);
                return false;
            }
            return true;
        }

        MYSQL* connection_ = nullptr;
        std::string dbName_;
    };

    Database database;
    std::mutex databaseMutex;
}

bool connectToDatabase(std::string& error) { return database.connect(error); }
bool getPatientsFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getPatients(output, error); }
bool addPatientToDatabase(const string& name, int age, const string& gender,
                          const string& phone, const string& disease,
                          const string& bloodGroup, const string& address,
                          unsigned long long& id, string& error)
{
    std::lock_guard<std::mutex> lock(databaseMutex);
    return database.addPatient(name, age, gender, phone, disease, bloodGroup,
                               address, id, error);
}
bool deletePatientFromDatabase(int id, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.deletePatient(id, error); }
bool getDoctorsFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getDoctors(output, error); }
bool addDoctorToDatabase(const string& name, int age, const string& phone,
                         const string& specialization, double fee,
                         unsigned long long& id, string& error)
{
    std::lock_guard<std::mutex> lock(databaseMutex);
    return database.addDoctor(name, age, phone, specialization, fee, id, error);
}
bool getAppointmentsFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getAppointments(output, error); }
bool addAppointmentToDatabase(int patientId, int doctorId, const string& date,
                              const string& time, unsigned long long& id,
                              string& error)
{
    std::lock_guard<std::mutex> lock(databaseMutex);
    return database.addAppointment(patientId, doctorId, date, time, id, error);
}
bool getBillsFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getBills(output, error); }
bool addBillToDatabase(int patientId, int doctorId, double testCharges,
                       double medicineCharges, unsigned long long& id,
                       string& error)
{
    std::lock_guard<std::mutex> lock(databaseMutex);
    return database.addBill(patientId, doctorId, testCharges, medicineCharges,
                            id, error);
}
bool getBedsFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getBeds(output, error); }
bool addBedToDatabase(const string& ward, const string& bedNumber,
                      unsigned long long& id, string& error)
{
    std::lock_guard<std::mutex> lock(databaseMutex);
    return database.addBed(ward, bedNumber, id, error);
}
bool assignBedInDatabase(int bedId, int patientId, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.assignBed(bedId, patientId, error); }
bool releaseBedInDatabase(int bedId, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.releaseBed(bedId, error); }
bool dischargePatientInDatabase(int patientId, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.discharge(patientId, error); }
bool getDashboardFromDatabase(json& output, std::string& error) { std::lock_guard<std::mutex> lock(databaseMutex); return database.getDashboard(output, error); }

namespace
{
    string readFile(const filesystem::path& path)
    {
        ifstream file(path, ios::binary);
        if (!file) return {};
        ostringstream stream;
        stream << file.rdbuf();
        return stream.str();
    }

    void sendJson(httplib::Response& response, int status, const json& body)
    {
        response.status = status;
        response.set_header("Cache-Control", "no-store");
        response.set_content(body.dump(), "application/json");
    }

    bool parseRequest(const httplib::Request& request,
                      httplib::Response& response, json& input)
    {
        try
        {
            input = json::parse(request.body);
            return true;
        }
        catch (const json::parse_error&)
        {
            sendJson(response, 400, {{"error", "Invalid JSON request."}});
            return false;
        }
    }

    bool readStringField(const json& input, const char* field, string& value,
                         string& error, bool required)
    {
        const auto item = input.find(field);
        if (item == input.end() || item->is_null())
        {
            value.clear();
            if (required)
            {
                error = string(field) + " is required.";
                return false;
            }
            return true;
        }
        if (!item->is_string())
        {
            error = string(field) + " must be text.";
            return false;
        }
        value = item->get<string>();
        if (required && value.empty())
        {
            error = string(field) + " is required.";
            return false;
        }
        return true;
    }

    bool readIntegerField(const json& input, const char* field, int& value,
                          string& error, bool required)
    {
        const auto item = input.find(field);
        if (item == input.end() || item->is_null())
        {
            value = 0;
            if (required)
            {
                error = string(field) + " is required.";
                return false;
            }
            return true;
        }
        if (!item->is_number_integer())
        {
            error = string(field) + " must be a whole number.";
            return false;
        }
        const long long parsed = item->get<long long>();
        if (parsed < 0 || parsed > numeric_limits<int>::max())
        {
            error = string(field) + " is out of range.";
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    }

    bool readNumberField(const json& input, const char* field, double& value,
                         string& error)
    {
        const auto item = input.find(field);
        if (item == input.end() || !item->is_number())
        {
            error = string(field) + " must be a number.";
            return false;
        }
        value = item->get<double>();
        if (!isfinite(value) || value < 0)
        {
            error = string(field) + " must be a non-negative number.";
            return false;
        }
        return true;
    }
}

int main()
{
    string error;
    if (!connectToDatabase(error))
    {
        cerr << "Database connection failed: " << error << "\n";
        return 1;
    }

    httplib::Server server;
    const filesystem::path frontend = HOSPITAL_FRONTEND_DIR;

    server.Get("/", [&](const httplib::Request&, httplib::Response& response)
    {
        response.set_content(readFile(frontend / "index.html"), "text/html");
    });
    server.Get("/styles.css", [&](const httplib::Request&, httplib::Response& response)
    {
        response.set_content(readFile(frontend / "styles.css"), "text/css");
    });
    server.Get("/app.js", [&](const httplib::Request&, httplib::Response& response)
    {
        response.set_content(readFile(frontend / "app.js"), "application/javascript");
    });

    server.Get("/api/patients", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getPatientsFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });
    server.Post("/api/patients", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        string name, gender, phone, disease, bloodGroup, address;
        int age = 0;
        string error;
        const char* nameField = input.contains("full_name") ? "full_name" : "name";
        if (!readStringField(input, nameField, name, error, true) ||
            !readIntegerField(input, "age", age, error, false) ||
            !readStringField(input, "gender", gender, error, true) ||
            !readStringField(input, "phone", phone, error, true) ||
            !readStringField(input, "disease", disease, error, false) ||
            !readStringField(input, "blood_group", bloodGroup, error, false) ||
            !readStringField(input, "address", address, error, true))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        unsigned long long id = 0;
        if (!addPatientToSystem(name, age, gender, phone, disease, bloodGroup,
                                address, id, error))
            sendJson(response, 400, {{"error", error}});
        else sendJson(response, 201, {{"patient_id", id}, {"message", "Patient registered."}});
    });
    server.Delete(R"(/api/patients/(\d+))",
                  [](const httplib::Request& request, httplib::Response& response)
    {
        const int id = stoi(request.matches[1]);
        string error;
        if (!deletePatientFromSystem(id, error)) sendJson(response, 409, {{"error", error}});
        else sendJson(response, 200, {{"message", "Patient deleted."}});
    });

    server.Get("/api/doctors", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getDoctorsFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });
    server.Post("/api/doctors", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        string name, phone, specialization, error;
        int age = 0;
        double fee = 0;
        if (!readStringField(input, "name", name, error, true) ||
            !readIntegerField(input, "age", age, error, true) ||
            !readStringField(input, "phone", phone, error, true) ||
            !readStringField(input, "specialization", specialization, error, true) ||
            !readNumberField(input, "fee", fee, error))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        unsigned long long id = 0;
        if (!addDoctorToSystem(name, age, phone, specialization, fee, id, error))
            sendJson(response, 400, {{"error", error}});
        else sendJson(response, 201, {{"doctor_id", id}, {"message", "Doctor added."}});
    });

    server.Get("/api/appointments", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getAppointmentsFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });
    server.Post("/api/appointments", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        int patientId = 0, doctorId = 0;
        string date, time, error;
        if (!readIntegerField(input, "patient_id", patientId, error, true) ||
            !readIntegerField(input, "doctor_id", doctorId, error, true) ||
            !readStringField(input, "date", date, error, true) ||
            !readStringField(input, "time", time, error, true))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        unsigned long long id = 0;
        if (!addAppointmentToSystem(patientId, doctorId, date, time, id, error))
            sendJson(response, 400, {{"error", error}});
        else sendJson(response, 201, {{"appointment_id", id}, {"message", "Appointment booked."}});
    });

    server.Get("/api/bills", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getBillsFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });
    server.Post("/api/bills", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        int patientId = 0, doctorId = 0;
        double testCharges = 0, medicineCharges = 0;
        string error;
        if (!readIntegerField(input, "patient_id", patientId, error, true) ||
            !readIntegerField(input, "doctor_id", doctorId, error, true) ||
            !readNumberField(input, "test_charges", testCharges, error) ||
            !readNumberField(input, "medicine_charges", medicineCharges, error))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        unsigned long long id = 0;
        if (!addBillToSystem(patientId, doctorId, testCharges, medicineCharges,
                             id, error))
            sendJson(response, 400, {{"error", error}});
        else sendJson(response, 201, {{"bill_id", id}, {"message", "Bill created."}});
    });

    server.Get("/api/beds", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getBedsFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });
    server.Post("/api/beds", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        string ward, bedNumber, error;
        if (!readStringField(input, "ward", ward, error, true) ||
            !readStringField(input, "bed_number", bedNumber, error, true))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        unsigned long long id = 0;
        if (!addBedToSystem(ward, bedNumber, id, error))
            sendJson(response, 400, {{"error", error}});
        else sendJson(response, 201, {{"bed_id", id}, {"message", "Bed added."}});
    });
    server.Post(R"(/api/beds/(\d+)/assign)",
                [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        if (!input.is_object())
        {
            sendJson(response, 400, {{"error", "Request body must be an object."}});
            return;
        }
        const int bedId = stoi(request.matches[1]);
        string error;
        int patientId = 0;
        if (!readIntegerField(input, "patient_id", patientId, error, true))
        {
            sendJson(response, 400, {{"error", error}});
            return;
        }
        if (!assignBedInSystem(bedId, patientId, error)) sendJson(response, 400, {{"error", error}});
        else sendJson(response, 200, {{"message", "Bed assigned."}});
    });
    server.Post(R"(/api/beds/(\d+)/release)",
                [](const httplib::Request& request, httplib::Response& response)
    {
        const int bedId = stoi(request.matches[1]);
        string error;
        if (!releaseBedInSystem(bedId, error)) sendJson(response, 400, {{"error", error}});
        else sendJson(response, 200, {{"message", "Bed released."}});
    });
    server.Post("/api/discharge", [](const httplib::Request& request, httplib::Response& response)
    {
        json input;
        if (!parseRequest(request, response, input)) return;
        const int patientId = input.value("patient_id", 0);
        string error;
        if (!dischargePatientInSystem(patientId, error)) sendJson(response, 400, {{"error", error}});
        else sendJson(response, 200, {{"message", "Patient discharged."}});
    });
    server.Get("/api/stats", [](const httplib::Request&, httplib::Response& response)
    {
        json output;
        string error;
        if (!getDashboardFromDatabase(output, error)) sendJson(response, 500, {{"error", error}});
        else sendJson(response, 200, output);
    });

    cout << "Hospital server running at http://localhost:8080\n";
    server.listen("0.0.0.0", 8080);
    return 0;
}
