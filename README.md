# Hospital Management System

Ye project hospital ke patients, doctors, appointments, bills, beds aur discharge records ko manage karta hai.

Project teen layers mein divided hai:

1. **Frontend:** HTML, CSS aur JavaScript browser interface
2. **OOP layer:** `hospital.cpp` mein C++ classes aur system functions
3. **Database/API layer:** `Database.cpp` mein MySQL, JSON, HTTP aur API routes

## 1. Project structure

```text
hospital/
|-- hospital.cpp
|-- Database.cpp
|-- CMakeLists.txt
|-- frontend/
|   |-- index.html
|   |-- styles.css
|   `-- app.js
`-- build-api/
```

### hospital.cpp

`hospital.cpp` C++ ka OOP structure rakhta hai. Is mein SQL, HTTP aur JSON nahi likha gaya.

Main concepts:

- `namespace hospital`
- `Person` base class
- `Patient` aur `Doctor` derived classes
- `Appointment`, `Bill` aur `Bed` classes
- `HospitalManagementSystem` coordinator class
- Entity-specific `set` aur `add`/`assign`/`release` functions
- `Database.cpp` ke functions ke forward declarations

### Database.cpp

`Database.cpp` runtime backend hai.

Is mein:

- MySQL connection
- Database aur table creation
- Missing column migration
- CRUD/database SQL queries
- JSON request parsing
- HTTP API routes
- Static frontend files serve karna
- `main()` function

### frontend

Frontend browser par hospital interface show karta hai.

- `index.html`: sidebar, forms, tables aur dialogs
- `styles.css`: page layout aur design
- `app.js`: API calls, form validation, tables aur frontend actions

## 2. Technology stack

| Technology | Use |
|---|---|
| C++17 | OOP aur backend logic |
| CMake/MSVC | Project build |
| MySQL Connector/C | Database connection |
| MySQL Server | Data storage |
| cpp-httplib | Local HTTP API and frontend server |
| nlohmann-json | JSON request/response handling |
| HTML/CSS/JavaScript | Browser interface |

## 3. Complete application flow

```text
Browser
  |
  | HTML form
  v
Frontend JavaScript (app.js)
  |
  | Validation
  | JSON + HTTP request
  v
Database.cpp API route
  |
  | Typed C++ values
  v
hospital.cpp system wrapper
  |
  | Create entity object
  v
Entity class (Patient / Doctor / Bill / etc.)
  |
  | Database function call
  v
Database.cpp SQL implementation
  |
  v
MySQL database
```

### Example: Patient add flow

Patient add karte waqt complete flow ye hota hai:

```text
Add Patient button
  -> Patient form
  -> JavaScript validation and normalization
  -> POST /api/patients
  -> Database.cpp POST route
  -> addPatientToSystem()
  -> HospitalManagementSystem::addPatient()
  -> Patient::setPatient()
  -> Patient::add()
  -> addPatientToDatabase()
  -> INSERT INTO patients
  -> MySQL patient_id
  -> API response
  -> Frontend table refresh
```

### Database read and write flow

**Write operations** (patient/doctor add, appointment/bill create, bed assign/release,
patient delete/discharge) browser se POST/DELETE request ke zariye aati hain:

```text
Frontend form/action
  -> Database.cpp API route parses request
  -> hospital.cpp bridge function
  -> HospitalManagementSystem operation
  -> Relevant entity object and method
  -> Database.cpp typed database function
  -> MySQL INSERT / UPDATE / DELETE
  -> success or error response to frontend
```

MySQL ID create karne ke baad nayi record ID API response mein frontend ko milti hai.

**Read operations** (list patients, doctors, appointments, bills, beds, dashboard stats)
direct Database/API layer se hoti hain:

```text
Frontend requests GET /api/...
  -> Database.cpp API route
  -> get...FromDatabase()
  -> MySQL SELECT
  -> result converted to JSON
  -> frontend renders table or metrics
```

Read requests `hospital.cpp` entity classes se pass nahi hoti. Is project mein OOP
classes write/actions ko coordinate karti hain; read queries `Database.cpp` handle
karta hai.

## 4. C++ OOP concepts

### 4.1 Namespace

`using namespace std;` ki wajah se standard library types direct likhe ja sakte hain:

```cpp
string name;
```

Project classes `namespace hospital` mein hain:

```cpp
namespace hospital
{
    class Patient
    {
    };
}
```

`namespace` ke member ko access karne ke liye `::` use hota hai:

```cpp
hospital::hospitalSystem.addPatient(...);
```

`::` scope resolution operator hai. Dot `.` object ke member ko access karta hai:

```cpp
patient.add(id, error);
hospital::hospitalSystem
```

### 4.2 `Person` base class

`Person` common attributes rakhta hai:

- `name`
- `age`
- `phone`

```cpp
protected:
    string name;
    int age = 0;
    string phone;
```

`protected` fields derived classes mein accessible hain:

- `Patient`
- `Doctor`

`setPerson()` common person information set karta hai.

### 4.3 Inheritance

```cpp
class Patient : public Person
class Doctor : public Person
```

Inheritance ka matlab:

- `Patient` aur `Doctor`, `Person` ki properties inherit karte hain.
- Har derived class apne special attributes bhi rakhti hai.

### 4.4 Encapsulation

Class ke attributes normally `private` ya `protected` rakhe jaate hain.

```cpp
private:
    string gender;
    string disease;
```

Bahari code attributes ko direct access nahi karta; object ke public methods use hoti hain.

```cpp
patient.setPatient(...);
patient.add(id, error);
```

### 4.5 Destructor and virtual

`Person` mein ab custom destructor nahi hai, kyunki current code `Patient` ya
`Doctor` objects ko `Person*` ke zariye delete nahi karta aur `Person` ko extra
cleanup ki zaroorat nahi.

Agar future mein base-class pointer se derived object delete karna ho, to base
destructor ko `virtual` banana zaroori hota hai:

```cpp
class Person
{
public:
    virtual ~Person() = default;
};
```

Is project ke current flow mein yeh zaroorat nahi hai.

### 4.6 Classes and objects

Class design blueprint hai, object actual record ko represent karta hai.

```cpp
Patient patient;
patient.setPatient(...);
patient.add(id, error);
```

### 4.7 OOP ke four pillars: is project mein kya use hai?

#### Encapsulation

`Patient`, `Doctor`, `Appointment`, `Bill` aur `Bed` ke apne fields hain. Entity
fields `private` hain; `Person` ke common `name`, `age`, `phone` fields `protected`
hain, taake derived classes use kar saken. Bahar ka code `setPatient()`, `add()`,
`assign()` jaise public methods call karta hai.

#### Inheritance

```cpp
class Patient : public Person
class Doctor : public Person
```

`Patient` aur `Doctor`, `Person` se common `name`, `age`, `phone` fields aur
`setPerson()` inherit karte hain.

#### Abstraction

`HospitalManagementSystem::addPatient()` caller ko ek simple operation deta hai.
Woh andar `Patient` object banata, fields set karta, aur database save call karta.
Caller ko yeh steps manually karne ya SQL jaane ki zaroorat nahi. Isi tarah
`Patient::add()` typed database function ko call karta hai, jabke SQL
implementation `Database.cpp` mein chhupi rehti hai.

#### Polymorphism

Current code mein polymorphism **use nahi ho raha**. `Patient` aur `Doctor`
inherit karte hain, magar `Person` ke virtual methods override nahi karte aur
`Person*`/`Person&` ke zariye derived objects handle nahi hote. Is liye sirf
inheritance ko polymorphism nahi kehna chahiye.

## 5. hospital.cpp classes

### 5.1 Person

Common person attributes aur `setPerson()` function rakhta hai.

### 5.2 Patient

Attributes:

- name
- age
- gender
- phone
- disease
- blood group
- address

Functions:

- `setPatient()`
- `add()`
- `deleteRecord()`
- `discharge()`

Patient add ka flow:

```cpp
Patient patient;
patient.setPatient(...);
patient.add(id, error);
```

### 5.3 Doctor

Attributes:

- name
- age
- phone
- specialization
- fee

Functions:

- `setDoctor()`
- `add()`

### 5.4 Appointment

Attributes:

- patient ID
- doctor ID
- date
- time

Functions:

- `setAppointment()`
- `add()`

### 5.5 Bill

Attributes:

- patient ID
- doctor ID
- test charges
- medicine charges

Functions:

- `setBill()`
- `add()`

Doctor ki consultation fee frontend se manual nahi enter hoti. Billing form doctor ID leta hai aur backend doctors table ki fee doctor ID se fetch karta hai.

### 5.6 Bed

Attributes:

- bed ID
- ward
- bed number
- patient ID
- status

Functions:

- `setBed()`
- `add()`
- `assign()`
- `release()`

### 5.7 HospitalManagementSystem

Yeh overall hospital operations coordinate karta hai:

- `addPatient()`
- `deletePatient()`
- `addDoctor()`
- `addAppointment()`
- `addBill()`
- `addBed()`
- `assignBed()`
- `releaseBed()`
- `dischargePatient()`

Global object:

```cpp
HospitalManagementSystem hospitalSystem;
```

## 6. Function parameters ka meaning

### `const`

Data ko change nahi hone dene ke liye:

```cpp
bool add(...) const
```

`const` ka matlab function object ki normal values ko modify nahi karega.

### `&`

Reference pass hoti hai, is liye original caller variable update ho sakti hai:

```cpp
unsigned long long& id
string& error
```

Value-copy pass karne ki bajaye original variable pass hota hai.

### `unsigned`

`unsigned` negative values ko allow nahi karta.

```cpp
unsigned long long id
```

MySQL record ID positive hoti hai, is liye `unsigned long long` use hota hai.

Example:

```cpp
unsigned long long patientId = 0;
string error;

bool success = patient.add(patientId, error);

if (success)
{
    cout << "Patient ID: " << patientId << endl;
}
else
{
    cout << "Error: " << error << endl;
}
```

`bool` success/failure batata hai:

- `true`: operation successful
- `false`: operation failed

## 7. Forward declarations aur cross-file functions

`hospital.cpp` ke start mein declarations hain:

```cpp
bool addPatientToDatabase(...);
```

Yeh compiler ko batata hai ke function `hospital.cpp` ke baad `Database.cpp` mein implement ki gayi hai.

`CMakeLists.txt` dono files ko ek executable mein link karta hai:

```text
hospital.cpp + Database.cpp -> HospitalManagement.exe
```

Bridge functions in [hospital.cpp](hospital.cpp) ke end mein hain:

```cpp
addPatientToSystem()
addDoctorToSystem()
addAppointmentToSystem()
addBillToSystem()
addBedToSystem()
assignBedInSystem()
releaseBedInSystem()
dischargePatientInSystem()
```

Inka role:

```text
Database.cpp
  -> addPatientToSystem()
  -> hospitalSystem
  -> Patient
  -> addPatientToDatabase()
```

## 8. Database.cpp flow

### MySQL connection

Startup par `main()`:

1. `connectToDatabase(error)` call karta hai.
2. `HOSPITAL_DB_PASSWORD` read karta hai.
3. MySQL host, port, user aur database name read karta hai.
4. Database `hospital_management` create karta hai.
5. Tables create karta hai.
6. Existing tables ke missing columns add karta hai.

Environment variables:

| Variable | Default | Meaning |
|---|---|---|
| `HOSPITAL_DB_HOST` | `localhost` | MySQL host |
| `HOSPITAL_DB_PORT` | `3306` | MySQL port |
| `HOSPITAL_DB_USER` | `root` | MySQL user |
| `HOSPITAL_DB_PASSWORD` | Required | MySQL password |
| `HOSPITAL_DB_NAME` | `hospital_management` | Database name |

### Tables

Main tables:

```text
patients
doctors
appointments
bills
beds
```

IDs MySQL `AUTO_INCREMENT PRIMARY KEY` se automatically assign hoti hain:

- `patient_id`
- `doctor_id`
- `appointment_id`
- `bill_id`
- `bed_id`

Frontend IDs manually generate nahi karta.

### Database mutex

Database operations ek `std::mutex` ke andar execute hoti hain. Yeh ek waqt mein multiple requests ke database data race ko prevent karta hai.

## 9. API flow

Server port `8080` par listen karta hai:

```text
http://localhost:8080
```

Static routes:

| Route | File/Response |
|---|---|
| `GET /` | `frontend/index.html` |
| `GET /styles.css` | `frontend/styles.css` |
| `GET /app.js` | `frontend/app.js` |

Record API routes:

| Route | Method | Purpose |
|---|---|---|
| `/api/patients` | GET | Patients list |
| `/api/patients` | POST | Patient add |
| `/api/patients/:id` | DELETE | Patient delete |
| `/api/doctors` | GET | Doctors list |
| `/api/doctors` | POST | Doctor add |
| `/api/appointments` | GET | Appointments list |
| `/api/appointments` | POST | Appointment add |
| `/api/bills` | GET | Bills list |
| `/api/bills` | POST | Bill add |
| `/api/beds` | GET | Beds list |
| `/api/beds` | POST | Bed add |
| `/api/beds/:id/assign` | POST | Bed assign |
| `/api/beds/:id/release` | POST | Bed release |
| `/api/discharge` | POST | Patient discharge |
| `/api/stats` | GET | Dashboard stats |

## 10. JSON and API requests

Frontend patient form jaise data JSON mein bhejta hai:

```json
{
  "full_name": "Ali Khan",
  "age": 25,
  "gender": "Male",
  "phone": "03001234567",
  "disease": "Flu",
  "blood_group": "A+",
  "address": "Lahore"
}
```

API success response:

```json
{
  "patient_id": 31,
  "message": "Patient registered."
}
```

API error response:

```json
{
  "error": "Valid patient and doctor IDs are required."
}
```

## 11. Input validation and normalization

Form input validation aur text normalization `frontend/app.js` mein hoti hai:

- Patient: name, age, gender, phone, disease, blood group, address
- Doctor: name, age, phone, specialization, fee
- Appointment: patient/doctor IDs, valid calendar date, time
- Bill: patient/doctor IDs, test aur medicine charges
- Bed: supported ward, bed number
- Bed assignment/discharge: positive patient IDs
- Text fields trim hoti hain; blood group uppercase hota hai

Invalid input par JavaScript inline field errors show karta hai aur request submit nahi karta. `hospital.cpp` entity classes data ko store karke database functions ko call karti hain; un mein form validation ya text cleanup nahi hai.

`Database.cpp` mein API ke type/required-field parsing aur database reference/unique constraints baqi hain. Yeh client-side checks ka replacement nahi, balki direct API calls aur database integrity ke liye safeguards hain.

`updateBillDoctorFee()` validation nahi, UI convenience hai: doctor ID se fee dikhata hai. Bill ki actual fee backend database se verify karta hai.

## 12. Billing doctor fee flow

Billing form fields:

```text
Patient ID
Doctor ID
Doctor fee
Test charges
Medicine charges
```

Doctor fee field frontend par read-only hoti hai.

Doctor ID enter karne par:

1. Frontend `/api/doctors` se doctor list fetch karta hai.
2. Matching `doctor_id` find hota hai.
3. Matching doctor ki `fee` field mein show hoti hai.

Bill submit karte waqt:

1. Frontend doctor ID aur charges backend ko bhejta hai.
2. `Database.cpp` doctor ID ko doctors table mein verify karta hai.
3. Doctor ki fee database se read hoti hai.
4. Total calculate hota hai:

```text
total = doctor fee + test charges + medicine charges
```

Fee bill record ke saath database mein save hoti hai.

## 13. Build

MySQL service running honi chahiye aur dependencies install honi chahiye.

PowerShell se build:

```powershell
cd "C:\Users\Muaaz Ishtiaq\Desktop\hospital"
cmake --build build-api --config Debug
```

Release build:

```powershell
cmake --build build-api --config Release
```

Server ko build file lock se bachane ke liye currently running executable band karna zaroori hai.

## 14. Server run

### PowerShell

```powershell
$env:HOSPITAL_DB_HOST = "localhost"
$env:HOSPITAL_DB_PORT = "3306"
$env:HOSPITAL_DB_USER = "root"
$env:HOSPITAL_DB_PASSWORD = "APNA_MYSQL_PASSWORD"
$env:HOSPITAL_DB_NAME = "hospital_management"

.\build-api\Debug\HospitalManagement.exe
```

### Git Bash

```bash
cd "/c/Users/Muaaz Ishtiaq/Desktop/hospital"
export HOSPITAL_DB_HOST="localhost"
export HOSPITAL_DB_PORT="3306"
export HOSPITAL_DB_USER="root"
export HOSPITAL_DB_NAME="hospital_management"

read -s -p "MySQL password: " HOSPITAL_DB_PASSWORD
echo
export HOSPITAL_DB_PASSWORD

./build-api/Debug/HospitalManagement.exe
```

Start hone ke baad browser mein:

```text
http://localhost:8080
```

Server stop karne ke liye terminal mein:

```text
Ctrl+C
```

## 15. Typical add operations

Har entity ka same OOP pattern hota hai:

```cpp
Entity entity;
entity.setEntity(...);
entity.add(id, error);
```

Examples:

```cpp
Patient patient;
patient.setPatient(...);
patient.add(id, error);

Doctor doctor;
doctor.setDoctor(...);
doctor.add(id, error);

Appointment appointment;
appointment.setAppointment(...);
appointment.add(id, error);

Bill bill;
bill.setBill(...);
bill.add(id, error);

Bed bed;
bed.setBed(...);
bed.add(id, error);
```

## 16. Reference passing

Naye ID aur error results is pattern se return kiye jaate hain:

```cpp
unsigned long long& id
string& error
```

`&` reference ko denote karta hai:

- `id` mein inserted record ki ID milti hai.
- `error` mein failure ka message milta hai.
- Caller ko original variable update milti hai.

## 17. Scope resolution

`::` operator scope resolve karta hai.

Examples:

```cpp
hospital::hospitalSystem
hospital::hospitalSystem.addPatient(...)
std::string
```

Simple meaning:

- `hospital::hospitalSystem`: `hospital` namespace ka `hospitalSystem` object
- `std::string`: `std` namespace ka `string` type

## 18. Limitations

- `hospital.cpp` database implementation nahi karta.
- SQL sirf `Database.cpp` mein hai.
- Form validation aur normalization `frontend/app.js` mein hai.
- API parsing aur database constraints direct HTTP requests/data integrity ko protect karte hain.
- Existing running executable ko rebuild se pehle band karna parta hai.
