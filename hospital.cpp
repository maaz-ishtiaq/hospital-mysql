#include <string>

using namespace std;

bool addPatientToDatabase(const string& fullName, int age, const string& gender,
                         const string& phone, const string& disease,
                         const string& bloodGroup, const string& address,
                         unsigned long long& id, string& error);
bool deletePatientFromDatabase(int id, string& error);
bool addDoctorToDatabase(const string& name, int age, const string& phone,
                         const string& specialization, double fee,
                         unsigned long long& id, string& error);
bool addAppointmentToDatabase(int patientId, int doctorId, const string& date,
                              const string& time, unsigned long long& id,
                              string& error);
bool addBillToDatabase(int patientId, int doctorId, double testCharges,
                       double medicineCharges, unsigned long long& id,
                       string& error);
bool addBedToDatabase(const string& ward, const string& bedNumber,
                      unsigned long long& id, string& error);
bool assignBedInDatabase(int bedId, int patientId, string& error);
bool releaseBedInDatabase(int bedId, string& error);
bool dischargePatientInDatabase(int patientId, string& error);

namespace hospital
{
    class Person
    {
    protected:
        string name;
        int age = 0;
        string phone;

    public:
        void setPerson(string personName, int personAge, string personPhone)
        {
            name = personName;
            age = personAge;
            phone = personPhone;
        }

        virtual ~Person() {}
    };

    class Patient : public Person
    {
    private:
        string gender;
        string disease;
        string bloodGroup;
        string address;

    public:
        void setPatient(string patientName, int patientAge,
                        string patientGender, string patientPhone,
                        string patientDisease, string patientBloodGroup,
                        string patientAddress)
        {
            setPerson(patientName, patientAge, patientPhone);
            gender = patientGender;
            disease = patientDisease;
            bloodGroup = patientBloodGroup;
            address = patientAddress;
        }

        bool add(unsigned long long& id, string& error) const
        {
            return addPatientToDatabase(name, age, gender, phone, disease,
                                        bloodGroup, address, id, error);
        }

        bool deleteRecord(int patientId, string& error)
        {
            return deletePatientFromDatabase(patientId, error);
        }

        bool discharge(int patientId, string& error)
        {
            return dischargePatientInDatabase(patientId, error);
        }
    };

    class Doctor : public Person
    {
    private:
        string specialization;
        double fee = 0;

    public:
        void setDoctor(string doctorName, int doctorAge, string doctorPhone,
                       string doctorSpecialization, double doctorFee)
        {
            setPerson(doctorName, doctorAge, doctorPhone);
            specialization = doctorSpecialization;
            fee = doctorFee;
        }

        bool add(unsigned long long& id, string& error) const
        {
            return addDoctorToDatabase(name, age, phone, specialization,
                                       fee, id, error);
        }
    };

    class Appointment
    {
    private:
        int patientId = 0;
        int doctorId = 0;
        string date;
        string time;

    public:
        void setAppointment(int appointmentPatientId, int appointmentDoctorId,
                            string appointmentDate, string appointmentTime)
        {
            patientId = appointmentPatientId;
            doctorId = appointmentDoctorId;
            date = appointmentDate;
            time = appointmentTime;
        }

        bool add(unsigned long long& id, string& error) const
        {
            return addAppointmentToDatabase(patientId, doctorId, date, time,
                                            id, error);
        }
    };

    class Bill
    {
    private:
        int patientId = 0;
        int doctorId = 0;
        double testCharges = 0;
        double medicineCharges = 0;

    public:
        void setBill(int billPatientId, int billDoctorId,
                     double tests, double medicine)
        {
            patientId = billPatientId;
            doctorId = billDoctorId;
            testCharges = tests;
            medicineCharges = medicine;
        }

        bool add(unsigned long long& id, string& error) const
        {
            return addBillToDatabase(patientId, doctorId, testCharges,
                                     medicineCharges, id, error);
        }
    };

    class Bed
    {
    private:
        int bedId = 0;
        string ward;
        string bedNumber;
        int patientId = 0;
        string status = "Available";

    public:
        void setBed(string bedWard, string number)
        {
            ward = bedWard;
            bedNumber = number;
        }

        bool add(unsigned long long& id, string& error) const
        {
            return addBedToDatabase(ward, bedNumber, id, error);
        }

        bool assign(int bedToAssign, int patientToAssign, string& error)
        {
            bedId = bedToAssign;
            patientId = patientToAssign;
            status = "Occupied";
            return assignBedInDatabase(bedId, patientId, error);
        }

        bool release(int bedToRelease, string& error)
        {
            bedId = bedToRelease;
            patientId = 0;
            status = "Available";
            return releaseBedInDatabase(bedId, error);
        }
    };

    class HospitalManagementSystem
    {
    public:
        bool addPatient(string name, int age, string gender, string phone,
                        string disease, string bloodGroup, string address,
                        unsigned long long& id, string& error)
        {
            Patient patient;
            patient.setPatient(name, age, gender, phone, disease,
                               bloodGroup, address);
            return patient.add(id, error);
        }

        bool deletePatient(int id, string& error)
        {
            Patient patient;
            return patient.deleteRecord(id, error);
        }

        bool addDoctor(string name, int age, string phone,
                       string specialization, double fee,
                       unsigned long long& id, string& error)
        {
            Doctor doctor;
            doctor.setDoctor(name, age, phone, specialization, fee);
            return doctor.add(id, error);
        }

        bool addAppointment(int patientId, int doctorId, string date,
                            string time, unsigned long long& id,
                            string& error)
        {
            Appointment appointment;
            appointment.setAppointment(patientId, doctorId, date, time);
            return appointment.add(id, error);
        }

        bool addBill(int patientId, int doctorId, double tests,
                     double medicine, unsigned long long& id, string& error)
        {
            Bill bill;
            bill.setBill(patientId, doctorId, tests, medicine);
            return bill.add(id, error);
        }

        bool addBed(string ward, string bedNumber,
                    unsigned long long& id, string& error)
        {
            Bed bed;
            bed.setBed(ward, bedNumber);
            return bed.add(id, error);
        }

        bool assignBed(int bedId, int patientId, string& error)
        {
            Bed bed;
            return bed.assign(bedId, patientId, error);
        }

        bool releaseBed(int bedId, string& error)
        {
            Bed bed;
            return bed.release(bedId, error);
        }

        bool dischargePatient(int patientId, string& error)
        {
            Patient patient;
            return patient.discharge(patientId, error);
        }
    };

    HospitalManagementSystem hospitalSystem;
}

bool addPatientToSystem(const string& name, int age, const string& gender,
                        const string& phone, const string& disease,
                        const string& bloodGroup, const string& address,
                        unsigned long long& id, string& error)
{
    return hospital::hospitalSystem.addPatient(name, age, gender, phone,
                                               disease, bloodGroup, address,
                                               id, error);
}

bool deletePatientFromSystem(int id, string& error)
{
    return hospital::hospitalSystem.deletePatient(id, error);
}

bool addDoctorToSystem(const string& name, int age, const string& phone,
                       const string& specialization, double fee,
                       unsigned long long& id, string& error)
{
    return hospital::hospitalSystem.addDoctor(name, age, phone, specialization,
                                              fee, id, error);
}

bool addAppointmentToSystem(int patientId, int doctorId, const string& date,
                            const string& time, unsigned long long& id,
                            string& error)
{
    return hospital::hospitalSystem.addAppointment(patientId, doctorId, date,
                                                   time, id, error);
}

bool addBillToSystem(int patientId, int doctorId, double testCharges,
                     double medicineCharges, unsigned long long& id,
                     string& error)
{
    return hospital::hospitalSystem.addBill(patientId, doctorId, testCharges,
                                            medicineCharges, id, error);
}

bool addBedToSystem(const string& ward, const string& bedNumber,
                    unsigned long long& id, string& error)
{
    return hospital::hospitalSystem.addBed(ward, bedNumber, id, error);
}

bool assignBedInSystem(int bedId, int patientId, string& error)
{
    return hospital::hospitalSystem.assignBed(bedId, patientId, error);
}

bool releaseBedInSystem(int bedId, string& error)
{
    return hospital::hospitalSystem.releaseBed(bedId, error);
}

bool dischargePatientInSystem(int patientId, string& error)
{
    return hospital::hospitalSystem.dischargePatient(patientId, error);
}
