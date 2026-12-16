const API = "/api";
let patients = [];
let doctors = [];
let activeModule = "overview";
let toastTimer;

const $ = (selector) => document.querySelector(selector);

function escapeHtml(value) {
    return String(value ?? "").replace(/[&<>"']/g, character =>
        ({ "&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;" }[character]));
}

async function request(path, options = {}) {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 8000);
    try {
        const response = await fetch(API + path, {
            ...options,
            signal: controller.signal,
            headers: {
                Accept:"application/json",
                ...(options.body ? {"Content-Type":"application/json"} : {}),
                ...options.headers
            }
        });
        const text = await response.text();
        let data = {};
        if (text) {
            try { data = JSON.parse(text); }
            catch { throw new Error("API returned invalid JSON."); }
        }
        if (!response.ok) throw new Error(data.error || data.message || "Request failed.");
        return data;
    } catch (error) {
        if (error.name === "AbortError") {
            throw new Error("Backend response timed out. Check that the hospital server is running.");
        }
        if (error instanceof TypeError) {
            throw new Error("Backend is offline. Start the hospital server, then retry.");
        }
        throw error;
    } finally {
        clearTimeout(timeout);
    }
}

function setConnection(connected) {
    $("#connectionPill").classList.toggle("connected", connected);
    $("#connectionPill").classList.toggle("disconnected", !connected);
    $("#connectionText").textContent = connected ? "API connected" : "API offline";
    $("#apiNotice").hidden = connected;
}

function toast(message, error = false) {
    const element = $("#toast");
    element.textContent = message;
    element.classList.toggle("error", error);
    element.classList.add("visible");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => element.classList.remove("visible"), 3200);
}

function clearFieldError(form, name) {
    const field = form.elements.namedItem(name);
    if (!field) return;
    field.classList.remove("input-invalid");
    field.removeAttribute("aria-invalid");
    const error = field.closest(".form-field")?.querySelector(".field-error");
    if (error) error.textContent = "";
}

function clearFormValidation(form, errorSelector) {
    form.querySelectorAll(".field-error").forEach(error => error.textContent = "");
    form.querySelectorAll(".input-invalid").forEach(field => {
        field.classList.remove("input-invalid");
        field.removeAttribute("aria-invalid");
    });
    const summary = $(errorSelector);
    summary.hidden = true;
    summary.textContent = "";
}

function setFieldError(form, name, message) {
    const field = form.elements.namedItem(name);
    if (!field) return;
    field.classList.add("input-invalid");
    field.setAttribute("aria-invalid", "true");
    const error = field.closest(".form-field")?.querySelector(".field-error");
    if (error) error.textContent = message;
}

function isValidName(value) {
    return value.length >= 2 && value.length <= 100 && value.trim().length > 0;
}

function isValidPhone(value) {
    let digits = 0;
    for (let index = 0; index < value.length; index += 1) {
        const character = value[index];
        if (/\d/.test(character)) {
            digits += 1;
        } else if (character === "+" && index === 0) {
            continue;
        } else if (![" ", "-", "(", ")"].includes(character)) {
            return false;
        }
    }
    return digits >= 10 && digits <= 15;
}

function isValidDate(value) {
    const match = /^(\d{4})-(\d{2})-(\d{2})$/.exec(value);
    if (!match) return false;
    const year = Number(match[1]);
    const month = Number(match[2]);
    const day = Number(match[3]);
    if (month < 1 || month > 12) return false;
    const leapYear = year % 400 === 0 || (year % 4 === 0 && year % 100 !== 0);
    const daysInMonth = [31, leapYear ? 29 : 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31];
    return day >= 1 && day <= daysInMonth[month - 1];
}

function isValidTime(value) {
    const match = /^(\d{2}):(\d{2})$/.exec(value);
    if (!match) return false;
    const hour = Number(match[1]);
    const minute = Number(match[2]);
    return hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59;
}

function validatePatientForm(form, payload) {
    clearFormValidation(form, "#formError");
    payload.full_name = String(payload.full_name ?? "").trim();
    payload.phone = String(payload.phone ?? "").trim();
    payload.address = String(payload.address ?? "").trim();
    payload.gender = String(payload.gender ?? "").trim();
    payload.disease = String(payload.disease ?? "").trim();
    payload.blood_group = String(payload.blood_group ?? "").trim().toUpperCase();
    const errors = [];
    const age = payload.age === "" ? 0 : Number(payload.age);
    if (!isValidName(payload.full_name)) {
        errors.push(["full_name", "Name must be 2 to 100 characters."]);
    }
    if (!Number.isInteger(age) || age < 0 || age > 150) {
        errors.push(["age", "Age must be a whole number from 1 to 150, or left blank."]);
    } else {
        payload.age = age;
    }
    if (!["Male", "Female", "Other"].includes(payload.gender)) {
        errors.push(["gender", "Select Male, Female, or Other."]);
    }
    if (!isValidPhone(payload.phone)) {
        errors.push(["phone", "Phone must contain 10 to 15 digits."]);
    }
    if (payload.disease.length > 150) {
        errors.push(["disease", "Disease must be 150 characters or fewer."]);
    }
    if (payload.blood_group &&
        !["A+", "A-", "B+", "B-", "AB+", "AB-", "O+", "O-"].includes(payload.blood_group)) {
        errors.push(["blood_group", "Enter a valid blood group, such as A+ or O-."]);
    }
    if (payload.address.length < 5 || payload.address.length > 255) {
        errors.push(["address", "Address must be between 5 and 255 characters."]);
    }
    if (!errors.length) return true;
    errors.forEach(([field, message]) => setFieldError(form, field, message));
    return false;
}

function validateModuleForm(form, moduleName, payload) {
    clearFormValidation(form, "#moduleFormError");
    const errors = [];
    const requiredText = (field, label, min = 1, max = 100) => {
        payload[field] = String(payload[field] ?? "").trim();
        if (payload[field].length < min || payload[field].length > max) {
            errors.push([field, `${label} must be ${min} to ${max} characters.`]);
        }
    };
    const positiveId = (field, label) => {
        const id = Number(payload[field]);
        if (!Number.isInteger(id) || id < 1) {
            errors.push([field, `Enter a valid ${label} ID.`]);
        } else {
            payload[field] = id;
        }
    };
    const nonNegativeAmount = (field, label) => {
        const amount = Number(payload[field]);
        if (payload[field] === "" || !Number.isFinite(amount) ||
            amount < 0 || amount > 99999999.99) {
            errors.push([field, `${label} must be between 0 and 99,999,999.99.`]);
        } else {
            payload[field] = amount;
        }
    };

    if (moduleName === "doctors") {
        requiredText("name", "Name", 2);
        if (payload.name && !isValidName(payload.name)) {
            errors.push(["name", "Name must be 2 to 100 characters."]);
        }
        const age = Number(payload.age);
        if (!Number.isInteger(age) || age < 1 || age > 150) {
            errors.push(["age", "Age must be a whole number from 1 to 150."]);
        } else {
            payload.age = age;
        }
        payload.phone = String(payload.phone ?? "").trim();
        if (!isValidPhone(payload.phone)) {
            errors.push(["phone", "Phone must contain 10 to 15 digits."]);
        }
        requiredText("specialization", "Specialization", 2);
        nonNegativeAmount("fee", "Consultation fee");
    } else if (moduleName === "appointments") {
        positiveId("patient_id", "patient");
        positiveId("doctor_id", "doctor");
        payload.date = String(payload.date ?? "").trim();
        payload.time = String(payload.time ?? "").trim();
        if (!isValidDate(payload.date)) {
            errors.push(["date", "Enter a valid appointment date."]);
        }
        if (!isValidTime(payload.time)) {
            errors.push(["time", "Enter a valid appointment time."]);
        }
    } else if (moduleName === "bills") {
        positiveId("patient_id", "patient");
        positiveId("doctor_id", "doctor");
        nonNegativeAmount("test_charges", "Test charges");
        nonNegativeAmount("medicine_charges", "Medicine charges");
    } else if (moduleName === "beds") {
        if (!["General Ward", "ICU", "Children Ward", "Emergency"].includes(payload.ward)) {
            errors.push(["ward", "Select a valid hospital ward."]);
        }
        requiredText("bed_number", "Bed number", 1, 30);
    } else if (moduleName === "discharge") {
        positiveId("patient_id", "patient");
    }

    if (!errors.length) return true;
    errors.forEach(([field, message]) => setFieldError(form, field, message));
    return false;
}

async function validateModuleReferences(moduleName, form, payload) {
    if (["appointments", "bills"].includes(moduleName)) {
        const patientsData = await request("/patients");
        if (!patientsData.some(patient =>
            Number(patient.patient_id) === payload.patient_id)) {
            setFieldError(form, "patient_id", "That patient ID is not in the system.");
            return false;
        }
        const doctorsData = await request("/doctors");
        const doctor = doctorsData.find(item =>
            Number(item.doctor_id) === payload.doctor_id);
        if (!doctor) {
            setFieldError(form, "doctor_id", "That doctor ID is not in the system.");
            return false;
        }
        if (moduleName === "bills") {
            const fee = Number(doctor.fee);
            if (!Number.isFinite(fee) || fee < 0) {
                throw new Error("Could not read the consultation fee for that doctor.");
            }
            form.elements.namedItem("doctor_fee").value = fee.toFixed(2);
        }
    }
    if (moduleName === "beds") {
        const bedsData = await request("/beds");
        if (bedsData.some(bed =>
            bed.ward.toLowerCase() === payload.ward.toLowerCase() &&
            bed.bed_number.toLowerCase() === payload.bed_number.toLowerCase())) {
            setFieldError(form, "bed_number", "That bed number already exists in this ward.");
            return false;
        }
    }
    return true;
}

async function updateBillDoctorFee(form) {
    const doctorIdField = form.elements.namedItem("doctor_id");
    const feeField = form.elements.namedItem("doctor_fee");
    const doctorId = Number(doctorIdField.value);
    feeField.value = "";

    if (!Number.isInteger(doctorId) || doctorId < 1) return;

    try {
        const doctorsData = await request("/doctors");
        if (Number(doctorIdField.value) !== doctorId) return;
        const doctor = doctorsData.find(item =>
            Number(item.doctor_id) === doctorId);
        if (!doctor) {
            feeField.value = "";
            return;
        }
        const fee = Number(doctor.fee);
        if (!Number.isFinite(fee) || fee < 0) {
            throw new Error("Could not read the consultation fee for that doctor.");
        }
        feeField.value = fee.toFixed(2);
    } catch (error) {
        $("#moduleFormError").textContent = error.message;
        $("#moduleFormError").hidden = false;
    }
}

function normalizePatient(patient) {
    return {
        id: patient.patient_id ?? patient.id ?? "",
        name: patient.full_name ?? patient.name ?? "",
        age: patient.age ?? "",
        phone: patient.phone ?? "",
        gender: patient.gender ?? "",
        disease: patient.disease ?? "",
        blood: patient.blood_group ?? "",
        address: patient.address ?? ""
    };
}

async function loadPatients() {
    try {
        const data = await request("/patients");
        patients = data.map(normalizePatient);
        setConnection(true);
        renderPatients();
    } catch (error) {
        setConnection(false);
        $("#apiNoticeText").textContent = error.message;
        $("#patientsTableBody").innerHTML =
            '<tr><td class="table-message" colspan="6">Patient records unavailable.</td></tr>';
    }
}

function renderPatients() {
    const query = $("#searchInput").value.trim().toLowerCase();
    const filtered = patients.filter(patient =>
        [patient.id,patient.name,patient.gender,patient.phone,patient.address]
            .some(value => String(value).toLowerCase().includes(query)));
    $("#totalPatients").textContent = patients.length;
    $("#sidebarPatientCount").textContent = patients.length;
    $("#resultCount").textContent = `${filtered.length} patient${filtered.length === 1 ? "" : "s"}`;
    if (!filtered.length) {
        $("#patientsTableBody").innerHTML =
            '<tr><td class="table-message" colspan="6">No patient records found.</td></tr>';
        return;
    }
    $("#patientsTableBody").innerHTML = filtered.map((patient,index) => `
        <tr>
            <td><div class="patient-cell"><span class="patient-avatar avatar-${index % 4}">${escapeHtml(patient.name.split(/\s+/).slice(0,2).map(part => part[0]).join("").toUpperCase())}</span><div><div class="patient-name">${escapeHtml(patient.name)}</div><div class="patient-subtitle">${escapeHtml(patient.disease || "Registered patient")}</div></div></div></td>
            <td><span class="patient-id">PT-${String(patient.id).padStart(4,"0")}</span></td>
            <td>${escapeHtml(patient.gender || "—")}</td>
            <td>${escapeHtml(patient.phone)}</td>
            <td>${escapeHtml(patient.address || "—")}</td>
            <td><button class="text-button" data-delete-patient="${patient.id}">Delete</button></td>
        </tr>`).join("");
}

async function loadStats() {
    try {
        const stats = await request("/stats");
        $("#totalPatients").textContent = stats.total_patients;
        $("#overviewPatientCount").textContent = stats.total_patients;
        const appointmentNumber = document.querySelectorAll(".stat-number")[1];
        if (appointmentNumber) appointmentNumber.textContent = stats.todays_appointments;
        $("#sidebarDoctorCount").textContent = stats.total_doctors;
        $("#sidebarAppointmentCount").textContent = stats.total_appointments;
        $("#sidebarBillCount").textContent = stats.total_bills;
        $("#appointmentStatText").textContent = `${stats.total_appointments} appointments in system`;
        $("#todayAppointmentsText").textContent = `${stats.todays_appointments} scheduled today`;
        $("#availableBeds").textContent = stats.available_beds;
        $("#bedStatText").textContent = `${stats.occupied_beds} bed${stats.occupied_beds === 1 ? "" : "s"} occupied`;
        $("#availableBedsMetric").textContent = stats.available_beds;
        $("#occupiedBedsMetricText").textContent = `${stats.occupied_beds} occupied`;
        $("#totalDoctors").textContent = stats.total_doctors;
        $("#totalBills").textContent = stats.total_bills;
        $("#totalRevenue").textContent = `Revenue: Rs. ${Number(stats.total_revenue).toLocaleString("en-PK")}`;
        $("#totalAppointments").textContent = stats.total_appointments;
        const totalBeds = stats.available_beds + stats.occupied_beds;
        const occupancy = totalBeds ? Math.round(stats.occupied_beds / totalBeds * 100) : 0;
        const pageSummaries = {
            patients: {
                label: "Total patients",
                value: stats.total_patients,
                foot: "Registered in the system"
            },
            doctors: {
                label: "Total doctors",
                value: stats.total_doctors,
                foot: "Registered medical staff"
            },
            appointments: {
                label: "Total appointments",
                value: stats.total_appointments,
                foot: "Appointments in the system",
                extra: {
                    label: "Appointments today",
                    value: stats.todays_appointments,
                    foot: "Scheduled for today"
                }
            },
            bills: {
                label: "Total bills",
                value: stats.total_bills,
                foot: `Revenue: Rs. ${Number(stats.total_revenue).toLocaleString("en-PK")}`
            },
            beds: {
                label: "Total beds",
                value: totalBeds,
                foot: `${stats.available_beds} available, ${stats.occupied_beds} occupied`,
                extra: {
                    label: "Bed occupancy",
                    value: `${occupancy}%`,
                    foot: `${stats.occupied_beds} occupied / ${totalBeds} total`
                }
            },
            discharge: {
                label: "Patients awaiting discharge",
                value: stats.occupied_beds,
                foot: "Currently occupying hospital beds"
            }
        };
        const pageSummary = pageSummaries[activeModule];
        if (pageSummary) {
            $("#moduleStatLabel").textContent = pageSummary.label;
            $("#moduleStatNumber").textContent = pageSummary.value;
            $("#moduleStatFoot").textContent = pageSummary.foot;
            $("#moduleStatExtra").hidden = !pageSummary.extra;
            $("#moduleStats").classList.toggle("has-extra", Boolean(pageSummary.extra));
            if (pageSummary.extra) {
                $("#moduleStatExtraLabel").textContent = pageSummary.extra.label;
                $("#moduleStatExtraNumber").textContent = pageSummary.extra.value;
                $("#moduleStatExtraFoot").textContent = pageSummary.extra.foot;
            }
        } else {
            $("#moduleStatExtra").hidden = true;
            $("#moduleStats").classList.remove("has-extra");
        }
        $("#sidebarBedCount").textContent = totalBeds;
        $("#sidebarDischargeCount").textContent = stats.occupied_beds;
        $("#bedOccupancy").textContent = `${occupancy}%`;
        $("#occupiedBedsText").textContent = `${stats.occupied_beds} occupied / ${totalBeds} total`;
        setConnection(true);
    } catch (error) {
        setConnection(false);
        $("#apiNoticeText").textContent = error.message;
    }
}

async function loadDoctorsOverview() {
    if (!$("#doctorFeeFilter") || !$("#overviewDoctorsBody")) return;
    try {
        doctors = await request("/doctors");
        renderDoctorsOverview();
    } catch (error) {
        $("#overviewDoctorsBody").innerHTML =
            `<tr><td class="table-message" colspan="4">${escapeHtml(error.message)}</td></tr>`;
    }
}

function renderDoctorsOverview() {
    const direction = $("#doctorFeeFilter").value;
    const sorted = [...doctors].sort((first, second) => {
        const firstFee = Number(first.fee);
        const secondFee = Number(second.fee);
        return direction === "high" ? secondFee - firstFee : firstFee - secondFee;
    });

    if (!sorted.length) {
        $("#overviewDoctorsBody").innerHTML =
            '<tr><td class="table-message" colspan="4">No doctors found.</td></tr>';
        return;
    }

    $("#overviewDoctorsBody").innerHTML = sorted.map(doctor => `
        <tr>
            <td><strong>${escapeHtml(doctor.name)}</strong></td>
            <td>${escapeHtml(doctor.specialization || "—")}</td>
            <td>${escapeHtml(doctor.phone || "—")}</td>
            <td><span class="fee-value">Rs. ${Number(doctor.fee).toLocaleString("en-PK")}</span></td>
        </tr>`).join("");
}

const modules = {
    doctors: {
        title:"Doctors", description:"Manage doctors and consultation fees.",
        add:"Add doctor", endpoint:"/doctors",
        fields:[
            ["name","Full name","text"],
            ["age","Age","number"],
            ["phone","Phone","tel"],
            ["specialization","Specialization","text"],
            ["fee","Consultation fee","number"]
        ],
        columns:["Doctor ID","Name","Age","Phone","Specialization","Fee"],
        keys:["doctor_id","name","age","phone","specialization","fee"]
    },
    appointments: {
        title:"Appointments", description:"Book and view patient appointments.",
        add:"Book appointment", endpoint:"/appointments",
        fields:[
            ["patient_id","Patient ID","number"],
            ["doctor_id","Doctor ID","number"],
            ["date","Date","date"],
            ["time","Time","time"]
        ],
        columns:["Appointment","Patient","Doctor","Date","Time","Status"],
        keys:["appointment_id","patient_name","doctor_name","date","time","status"]
    },
    bills: {
        title:"Billing", description:"Create and view patient bills.",
        add:"Create bill", endpoint:"/bills",
        fields:[
            ["patient_id","Patient ID","number"],
            ["doctor_id","Doctor ID","number"],
            ["doctor_fee","Doctor fee (automatic)","number"],
            ["test_charges","Test charges","number"],
            ["medicine_charges","Medicine charges","number"]
        ],
        columns:["Bill","Patient","Doctor ID","Doctor","Doctor Fee","Tests","Medicine","Total","Date"],
        keys:["bill_id","patient_name","doctor_id","doctor_name","doctor_fee","test_charges","medicine_charges","total","date"]
    },
    beds: {
        title:"Bed Management", description:"Add, assign and release hospital beds.",
        add:"Add bed", endpoint:"/beds",
        fields:[
            ["ward","Ward","select:General Ward,ICU,Children Ward,Emergency"],
            ["bed_number","Bed number","text"]
        ],
        columns:["Bed","Ward","Number","Status","Patient"],
        keys:["bed_id","ward","bed_number","status","patient_name"]
    },
    discharge: {
        title:"Patient Discharge", description:"Release all beds assigned to a patient.",
        add:"Discharge patient", endpoint:"/discharge",
        fields:[["patient_id","Patient ID","number"]],
        columns:["Discharge"],
        keys:["patient_name"]
    }
};

async function loadModule(moduleName) {
    const module = modules[moduleName];
    if (!module) return;
    $("#moduleTitle").textContent = module.title;
    $("#moduleDescription").textContent = module.description;
    $("#moduleAddLabel").textContent = module.add;
    $("#moduleAddButton").hidden = moduleName === "discharge";
    $("#moduleTableHead").innerHTML = module.columns.map(name => `<th>${escapeHtml(name)}</th>`).join("") +
        (moduleName === "beds" ? "<th>Action</th>" : "");
    $("#moduleTableBody").innerHTML =
        '<tr><td class="table-message" colspan="99">Loading...</td></tr>';
    if (moduleName === "discharge") {
        $("#moduleTableHead").innerHTML =
            "<th>Patient ID</th><th>Patient</th><th>Ward</th><th>Bed</th><th>Action</th>";
        try {
            const beds = await request("/beds");
            const occupied = beds.filter(bed => bed.status === "Occupied" && bed.patient_id);
            if (!occupied.length) {
                $("#moduleTableBody").innerHTML =
                    '<tr><td class="table-message" colspan="5">No patients are currently admitted.</td></tr>';
                return;
            }
            $("#moduleTableBody").innerHTML = occupied.map(bed => `
                <tr>
                    <td>${escapeHtml(bed.patient_id)}</td>
                    <td>${escapeHtml(bed.patient_name || "—")}</td>
                    <td>${escapeHtml(bed.ward)}</td>
                    <td>${escapeHtml(bed.bed_number)}</td>
                    <td><button class="text-button" data-discharge-patient="${escapeHtml(bed.patient_id)}">Discharge</button></td>
                </tr>`).join("");
        } catch (error) {
            $("#moduleTableBody").innerHTML =
                `<tr><td class="table-message" colspan="5">${escapeHtml(error.message)}</td></tr>`;
        }
        return;
    }

    try {
        const rows = await request(module.endpoint);
        if (!rows.length) {
            $("#moduleTableBody").innerHTML =
                '<tr><td class="table-message" colspan="99">No records found.</td></tr>';
            return;
        }
        $("#moduleTableBody").innerHTML = rows.map(row => `
            <tr>${module.keys.map(key => `<td>${escapeHtml(row[key] ?? "—")}</td>`).join("")}
            ${moduleName === "beds" ? `<td>
                ${row.status === "Available"
                    ? `<button class="text-button" data-assign-bed="${row.bed_id}">Assign</button>`
                    : `<button class="text-button" data-release-bed="${row.bed_id}">Release</button>`}
            </td>` : ""}</tr>`).join("");
    } catch (error) {
        $("#moduleTableBody").innerHTML =
            `<tr><td class="table-message" colspan="99">${escapeHtml(error.message)}</td></tr>`;
    }
}

function openModuleDialog() {
    const module = modules[activeModule];
    if (!module) return;
    $("#moduleDialogTitle").textContent = module.add;
    $("#moduleFormError").hidden = true;
    $("#moduleFormFields").innerHTML = module.fields.map(([name,label,type]) => {
        if (type.startsWith("select:")) {
            const options = type.substring(7).split(",");
            return `<label class="form-field form-field-wide"><span>${escapeHtml(label)} *</span>
                <select name="${name}" required><option value="">Select ${escapeHtml(label.toLowerCase())}</option>${options.map(option =>
                    `<option>${escapeHtml(option)}</option>`).join("")}</select>
                <small class="field-error"></small>
                </label>`;
        }
        const numericAttributes = {
            patient_id: 'min="1" step="1" inputmode="numeric"',
            doctor_id: 'min="1" step="1" inputmode="numeric"',
            age: 'min="1" max="150" step="1"',
            fee: 'min="0" max="99999999.99" step="0.01"',
            doctor_fee: 'min="0" max="99999999.99" step="0.01"',
            test_charges: 'min="0" max="99999999.99" step="0.01"',
            medicine_charges: 'min="0" max="99999999.99" step="0.01"'
        };
        const attributes = numericAttributes[name] || (name === "bed_number" ? 'maxlength="30"' : "");
        const inputMode = type === "tel" ? 'inputmode="tel"' : "";
        const readOnly = name === "doctor_fee"
            ? 'readonly aria-readonly="true" placeholder="Enter Doctor ID to load fee"'
            : "";
        return `<label class="form-field form-field-wide"><span>${escapeHtml(label)} *</span>
            <input name="${name}" type="${type}" ${attributes} ${inputMode} ${readOnly} required>
            <small class="field-error"></small>
            </label>`;
    }).join("");
    $("#moduleForm").reset();
    $("#moduleDialog").showModal();
}

function switchView(view) {
    activeModule = view;
    document.querySelectorAll(".nav-item").forEach(item =>
        item.classList.toggle("active", item.dataset.view === view));
    const isOverview = view === "overview";
    const isPatients = view === "patients";
    $("#overviewStats").hidden = !isOverview;
    $("#overviewMetrics").hidden = !isOverview;
    $("#moduleStats").hidden = isOverview;
    $("#patientsSection").hidden = !isPatients;
    $("#moduleSection").hidden = isOverview || isPatients;
    $("#addPatientButton").hidden = !isOverview && !isPatients;

    if (isOverview) {
        $("#breadcrumbCurrent").textContent = "Overview";
        $("#pageTitle").innerHTML = 'Good day, Administrator <span class="wave">✦</span>';
        $("#pageSubtitle").textContent = "Here’s what’s happening at your hospital today.";
        loadStats();
        loadDoctorsOverview();
    } else if (isPatients) {
        $("#breadcrumbCurrent").textContent = "Patients";
        $("#pageTitle").textContent = "Patient directory";
        $("#pageSubtitle").textContent = "Register and manage patient records.";
        loadStats();
        loadPatients();
    } else {
        $("#breadcrumbCurrent").textContent = modules[view]?.title || view;
        $("#pageTitle").textContent = modules[view]?.title || view;
        $("#pageSubtitle").textContent = modules[view]?.description || "";
        loadStats();
        loadModule(view);
    }
}

$("#todayDate").textContent = new Intl.DateTimeFormat("en",{weekday:"short",month:"short",day:"numeric",year:"numeric"}).format(new Date());
$("#addPatientButton").addEventListener("click", () => $("#patientDialog").showModal());
$("#closeDialogButton").addEventListener("click", () => $("#patientDialog").close());
$("#cancelDialogButton").addEventListener("click", () => $("#patientDialog").close());
$("#closeModuleDialog").addEventListener("click", () => $("#moduleDialog").close());
$("#cancelModuleDialog").addEventListener("click", () => $("#moduleDialog").close());
$("#moduleAddButton").addEventListener("click", openModuleDialog);
$("#refreshButton").addEventListener("click", loadPatients);
$("#retryButton").addEventListener("click", loadPatients);
$("#searchInput").addEventListener("input", renderPatients);

function clearEditedField(event) {
    const form = event.currentTarget;
    clearFieldError(form, event.target.name);
    const summary = form.querySelector(".dialog-error");
    summary.hidden = true;
    summary.textContent = "";
}

$("#patientForm").addEventListener("input", clearEditedField);
$("#patientForm").addEventListener("change", clearEditedField);
$("#moduleForm").addEventListener("input", clearEditedField);
$("#moduleForm").addEventListener("change", clearEditedField);

document.querySelectorAll("[data-view]").forEach(button =>
    button.addEventListener("click", () => switchView(button.dataset.view)));

$("#moduleForm").addEventListener("change", event => {
    if (activeModule === "bills" && event.target.name === "doctor_id") {
        updateBillDoctorFee(event.currentTarget);
    }
});

$("#patientForm").addEventListener("submit", async event => {
    event.preventDefault();
    const form = event.currentTarget;
    const formData = new FormData(form);
    const payload = Object.fromEntries(formData.entries());
    if (!validatePatientForm(form, payload)) return;
    const submitButton = $("#submitPatientButton");
    submitButton.disabled = true;
    try {
        await request("/patients",{method:"POST",body:JSON.stringify(payload)});
        $("#patientDialog").close();
        form.reset();
        await loadPatients();
        await loadStats();
        toast("Patient registered successfully.");
    } catch (error) {
        $("#formError").textContent = error.message;
        $("#formError").hidden = false;
    } finally {
        submitButton.disabled = false;
    }
});

$("#moduleForm").addEventListener("submit", async event => {
    event.preventDefault();
    const form = event.currentTarget;
    const payload = Object.fromEntries(new FormData(form).entries());
    if (!validateModuleForm(form, activeModule, payload)) return;
    for (const key of Object.keys(payload)) {
        if (["patient_id","doctor_id","age","fee","doctor_fee","test_charges","medicine_charges","bed_id"].includes(key)) {
            payload[key] = Number(payload[key]);
        }
    }
    const submitButton = $("#moduleSubmitButton");
    submitButton.disabled = true;
    try {
        if (!await validateModuleReferences(activeModule, form, payload)) return;
        await request(modules[activeModule].endpoint,{method:"POST",body:JSON.stringify(payload)});
        $("#moduleDialog").close();
        form.reset();
        await loadModule(activeModule);
        await loadStats();
        toast("Record saved successfully.");
    } catch (error) {
        $("#moduleFormError").textContent = error.message;
        $("#moduleFormError").hidden = false;
    } finally {
        submitButton.disabled = false;
    }
});

document.addEventListener("click", async event => {
    const deleteButton = event.target.closest("[data-delete-patient]");
    if (deleteButton) {
        if (!confirm("Delete this patient record?")) return;
        try {
            await request(`/patients/${deleteButton.dataset.deletePatient}`,{method:"DELETE"});
            await loadPatients();
            await loadStats();
            toast("Patient deleted.");
        } catch (error) { toast(error.message,true); }
        return;
    }

    const assignButton = event.target.closest("[data-assign-bed]");
    if (assignButton) {
        const patientIdInput = prompt("Enter Patient ID:");
        if (patientIdInput === null) return;
        const patientId = Number(patientIdInput.trim());
        if (!Number.isInteger(patientId) || patientId < 1) {
            toast("Enter a valid positive patient ID.", true);
            return;
        }
        try {
            const patientsData = await request("/patients");
            if (!patientsData.some(patient => Number(patient.patient_id) === patientId)) {
                toast("That patient ID is not in the system.", true);
                return;
            }
            await request(`/beds/${assignButton.dataset.assignBed}/assign`,{
                method:"POST", body:JSON.stringify({patient_id:patientId})
            });
            await loadModule("beds");
            await loadStats();
            toast("Bed assigned.");
        } catch (error) { toast(error.message,true); }
        return;
    }

    const releaseButton = event.target.closest("[data-release-bed]");
    if (releaseButton) {
        try {
            await request(`/beds/${releaseButton.dataset.releaseBed}/release`,{method:"POST",body:"{}"});
            await loadModule("beds");
            await loadStats();
            toast("Bed released.");
        } catch (error) { toast(error.message,true); }
        return;
    }

    const dischargeButton = event.target.closest("[data-discharge-patient]");
    if (dischargeButton) {
        const patientId = Number(dischargeButton.dataset.dischargePatient);
        if (!confirm(`Discharge patient ${patientId} and release their bed?`)) return;
        try {
            await request("/discharge", {
                method:"POST",
                body:JSON.stringify({patient_id:patientId})
            });
            await loadModule("discharge");
            await loadStats();
            toast("Patient discharged and bed released.");
        } catch (error) { toast(error.message,true); }
    }
});

loadPatients();
loadStats();
loadDoctorsOverview();
