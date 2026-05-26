// ============================================================
//  Mini CRM - Sales Pipeline System
//  SQLite3 + C++17 | Single file | No MySQL needed
//  Compile: g++ -std=c++17 -o crm main.cpp -lsqlite3
// ============================================================

#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <sstream>
#include <limits>
#include <ctime>
#include <cstdlib>
#include <algorithm>
#include <functional>
#include <unordered_map>
#include <sqlite3.h>

// ─── ANSI Colors ───
namespace C {
    const char* R  = "\033[0m";
    const char* B  = "\033[1m";
    const char* RD = "\033[91m";
    const char* GN = "\033[92m";
    const char* YL = "\033[93m";
    const char* BL = "\033[94m";
    const char* MG = "\033[95m";
    const char* CY = "\033[96m";
    const char* WH = "\033[97m";
    const char* GY = "\033[90m";
}

// ─── Types ───
using Row   = std::vector<std::string>;
using Table = std::vector<Row>;

// ─── Session ───
struct Session {
    bool logged_in = false;
    int  user_id   = 0;
    int  role_id   = 0;
    std::string full_name, username, territory;
};

// ─── Global DB handle ───
static sqlite3* DB = nullptr;

// ============================================================
//  DATABASE LAYER
// ============================================================

void db_open(const std::string& path = "crm.db") {
    if (sqlite3_open(path.c_str(), &DB) != SQLITE_OK) {
        std::cerr << "Cannot open DB: " << sqlite3_errmsg(DB) << "\n";
        std::exit(1);
    }
    sqlite3_exec(DB, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);
    sqlite3_exec(DB, "PRAGMA journal_mode = WAL;", nullptr, nullptr, nullptr);
}

// Execute SQL with no return value
bool db_exec(const std::string& sql) {
    char* err = nullptr;
    int rc = sqlite3_exec(DB, sql.c_str(), nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::cerr << C::RD << "SQL error: " << (err ? err : "?") << C::R << "\n";
        sqlite3_free(err);
        return false;
    }
    return true;
}

// Query with parameters → returns Table (first row = column names)
Table db_query(const std::string& sql,
               const std::vector<std::string>& params = {}) {
    Table result;
    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(DB, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << C::RD << "Prepare error: " << sqlite3_errmsg(DB)
                  << "\nSQL: " << sql << C::R << "\n";
        return result;
    }

    for (int i = 0; i < (int)params.size(); ++i)
        sqlite3_bind_text(stmt, i + 1, params[i].c_str(), -1, SQLITE_TRANSIENT);

    // Column headers
    int cols = sqlite3_column_count(stmt);
    Row header;
    for (int c = 0; c < cols; ++c)
        header.push_back(sqlite3_column_name(stmt, c));
    result.push_back(header);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Row row;
        for (int c = 0; c < cols; ++c) {
            const char* v = (const char*)sqlite3_column_text(stmt, c);
            row.push_back(v ? v : "NULL");
        }
        result.push_back(row);
    }
    sqlite3_finalize(stmt);
    return result;
}

// Execute INSERT/UPDATE/DELETE with params, return affected rows
int db_run(const std::string& sql,
           const std::vector<std::string>& params = {}) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(DB, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << C::RD << "Prepare error: " << sqlite3_errmsg(DB) << C::R << "\n";
        return -1;
    }
    for (int i = 0; i < (int)params.size(); ++i)
        sqlite3_bind_text(stmt, i + 1, params[i].c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    int changes = sqlite3_changes(DB);
    sqlite3_finalize(stmt);
    return changes;
}

long long db_last_id() { return sqlite3_last_insert_rowid(DB); }

// Column name → index map for a header row
std::unordered_map<std::string,int> col_map(const Row& hdr) {
    std::unordered_map<std::string,int> m;
    for (int i = 0; i < (int)hdr.size(); ++i) m[hdr[i]] = i;
    return m;
}

// ============================================================
//  UI HELPERS
// ============================================================

namespace UI {

void clear() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void pause() {
    std::cout << C::GY << "\n  [Press Enter to continue]" << C::R;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

void line(char ch = '-', int w = 80) {
    std::cout << C::GY << std::string(w, ch) << C::R << "\n";
}

void header(const std::string& t, const char* clr = C::CY) {
    clear();
    std::cout << "\n" << clr << C::B
              << std::string(80, '=') << "\n"
              << "  " << t << "\n"
              << std::string(80, '=') << C::R << "\n\n";
}

void ok(const std::string& m)   { std::cout << "\n  " << C::GN << C::B << "[OK] " << C::R << C::GN << m << C::R << "\n"; }
void err(const std::string& m)  { std::cout << "\n  " << C::RD << C::B << "[!] " << C::R << C::RD << m << C::R << "\n"; }
void info(const std::string& label, const std::string& val, const char* clr = C::WH) {
    std::cout << "  " << C::GY << std::setw(22) << std::left << label
              << C::R << clr << val << C::R << "\n";
}
void mitem(int n, const std::string& label, const std::string& hint = "") {
    std::cout << "  " << C::YL << C::B << "[" << n << "] " << C::R
              << C::WH << std::setw(30) << std::left << label
              << C::GY << hint << C::R << "\n";
}

// Print a query result as a table
void table(const Table& t, int maxRows = 40) {
    if (t.size() < 2) { std::cout << C::GY << "  (no records)\n" << C::R; return; }
    int cols = (int)t[0].size();
    std::vector<int> w(cols, 0);
    for (const auto& r : t)
        for (int c = 0; c < cols; ++c)
            w[c] = std::max(w[c], std::min((int)r[c].size(), 28));

    std::cout << "\n  " << C::BL << C::B;
    for (int c = 0; c < cols; ++c)
        std::cout << std::setw(w[c]+2) << std::left << t[0][c];
    std::cout << C::R << "\n";
    line('-', 80);

    int shown = 0;
    for (int r = 1; r < (int)t.size() && shown < maxRows; ++r, ++shown) {
        std::cout << "  ";
        for (int c = 0; c < cols; ++c) {
            std::string cell = t[r][c];
            if ((int)cell.size() > w[c]) cell = cell.substr(0, w[c]-1) + "~";
            std::cout << std::setw(w[c]+2) << std::left << cell;
        }
        std::cout << "\n";
    }
    line('-', 80);
    std::cout << C::GY << "  " << (t.size()-1) << " row(s)\n" << C::R;
}

std::string input(const std::string& prompt, bool required = true) {
    std::string v;
    while (true) {
        std::cout << "  " << C::CY << "> " << prompt << ": " << C::R;
        std::getline(std::cin, v);
        v.erase(0, v.find_first_not_of(" \t"));
        auto last = v.find_last_not_of(" \t");
        if (last != std::string::npos) v.erase(last + 1);
        else v.clear();
        if (!required || !v.empty()) return v;
        err("Required field.");
    }
}

int inputInt(const std::string& prompt, int lo = 0, int hi = 9999) {
    while (true) {
        std::string s = input(prompt);
        try {
            int v = std::stoi(s);
            if (v >= lo && v <= hi) return v;
            err("Enter " + std::to_string(lo) + " to " + std::to_string(hi));
        } catch (...) { err("Numbers only."); }
    }
}

double inputDouble(const std::string& prompt) {
    while (true) {
        std::string s = input(prompt);
        try { return std::stod(s); }
        catch (...) { err("Invalid number."); }
    }
}

bool confirm(const std::string& msg) {
    std::cout << "  " << C::YL << msg << " (y/N): " << C::R;
    std::string s; std::getline(std::cin, s);
    return !s.empty() && (s[0]=='y' || s[0]=='Y');
}

std::string timestamp() {
    time_t t = time(nullptr);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&t));
    return buf;
}

std::string today() {
    time_t t = time(nullptr);
    char buf[11];
    strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&t));
    return buf;
}

} // namespace UI

// ============================================================
//  SCHEMA SETUP (creates tables + seed data)
// ============================================================

void setup_schema() {
    // Tables
    db_exec(R"(
CREATE TABLE IF NOT EXISTS roles (
    role_id   INTEGER PRIMARY KEY,
    role_name TEXT NOT NULL UNIQUE
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS departments (
    dept_id   INTEGER PRIMARY KEY,
    dept_name TEXT NOT NULL
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS users (
    user_id       INTEGER PRIMARY KEY,
    role_id       INTEGER NOT NULL REFERENCES roles(role_id),
    dept_id       INTEGER REFERENCES departments(dept_id),
    username      TEXT NOT NULL UNIQUE,
    password_hash TEXT NOT NULL,
    first_name    TEXT NOT NULL,
    last_name     TEXT NOT NULL,
    email         TEXT,
    phone         TEXT,
    territory     TEXT,
    quota_monthly REAL DEFAULT 0,
    is_active     INTEGER DEFAULT 1,
    last_login    TEXT,
    created_at    TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS industries (
    industry_id   INTEGER PRIMARY KEY,
    industry_name TEXT NOT NULL UNIQUE
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS companies (
    company_id    INTEGER PRIMARY KEY,
    industry_id   INTEGER REFERENCES industries(industry_id),
    owner_id      INTEGER REFERENCES users(user_id),
    company_name  TEXT NOT NULL,
    website       TEXT,
    annual_revenue REAL,
    employee_count INTEGER,
    rating        TEXT DEFAULT 'UNKNOWN',
    city          TEXT,
    created_at    TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS contacts (
    contact_id INTEGER PRIMARY KEY,
    company_id INTEGER REFERENCES companies(company_id),
    owner_id   INTEGER REFERENCES users(user_id),
    first_name TEXT NOT NULL,
    last_name  TEXT,
    email      TEXT,
    phone      TEXT,
    job_title  TEXT,
    seniority  TEXT DEFAULT 'OTHER',
    lead_score INTEGER DEFAULT 0,
    status     TEXT DEFAULT 'ACTIVE',
    notes      TEXT,
    created_at TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS lead_sources (
    source_id   INTEGER PRIMARY KEY,
    source_name TEXT NOT NULL UNIQUE,
    channel     TEXT
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS leads (
    lead_id      INTEGER PRIMARY KEY,
    source_id    INTEGER REFERENCES lead_sources(source_id),
    owner_id     INTEGER REFERENCES users(user_id),
    contact_id   INTEGER REFERENCES contacts(contact_id),
    company_id   INTEGER REFERENCES companies(company_id),
    lead_name    TEXT NOT NULL,
    email        TEXT,
    phone        TEXT,
    company_name TEXT,
    job_title    TEXT,
    lead_score   INTEGER DEFAULT 0,
    status       TEXT DEFAULT 'NEW',
    priority     TEXT DEFAULT 'MEDIUM',
    budget       REAL DEFAULT 0,
    campaign     TEXT,
    notes        TEXT,
    is_converted INTEGER DEFAULT 0,
    converted_at TEXT,
    created_at   TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS pipelines (
    pipeline_id   INTEGER PRIMARY KEY,
    pipeline_name TEXT NOT NULL,
    is_default    INTEGER DEFAULT 0
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS pipeline_stages (
    stage_id       INTEGER PRIMARY KEY,
    pipeline_id    INTEGER NOT NULL REFERENCES pipelines(pipeline_id),
    stage_name     TEXT NOT NULL,
    stage_order    INTEGER NOT NULL,
    probability    INTEGER DEFAULT 0,
    is_closed_won  INTEGER DEFAULT 0,
    is_closed_lost INTEGER DEFAULT 0
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS deals (
    deal_id        INTEGER PRIMARY KEY,
    pipeline_id    INTEGER REFERENCES pipelines(pipeline_id),
    stage_id       INTEGER REFERENCES pipeline_stages(stage_id),
    lead_id        INTEGER REFERENCES leads(lead_id),
    contact_id     INTEGER REFERENCES contacts(contact_id),
    company_id     INTEGER REFERENCES companies(company_id),
    owner_id       INTEGER REFERENCES users(user_id),
    deal_name      TEXT NOT NULL,
    amount         REAL DEFAULT 0,
    probability    INTEGER DEFAULT 0,
    expected_close TEXT,
    actual_close   TEXT,
    deal_type      TEXT DEFAULT 'NEW_BUSINESS',
    lost_reason    TEXT,
    forecast_cat   TEXT DEFAULT 'PIPELINE',
    next_step      TEXT,
    is_active      INTEGER DEFAULT 1,
    created_at     TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS deal_stage_history (
    history_id INTEGER PRIMARY KEY,
    deal_id    INTEGER NOT NULL REFERENCES deals(deal_id),
    from_stage INTEGER,
    to_stage   INTEGER NOT NULL,
    changed_by INTEGER REFERENCES users(user_id),
    changed_at TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS products (
    product_id   INTEGER PRIMARY KEY,
    product_code TEXT NOT NULL UNIQUE,
    product_name TEXT NOT NULL,
    unit_price   REAL NOT NULL DEFAULT 0,
    tax_rate     REAL DEFAULT 18,
    is_active    INTEGER DEFAULT 1
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS deal_products (
    dp_id      INTEGER PRIMARY KEY,
    deal_id    INTEGER NOT NULL REFERENCES deals(deal_id),
    product_id INTEGER NOT NULL REFERENCES products(product_id),
    quantity   REAL DEFAULT 1,
    unit_price REAL NOT NULL,
    discount   REAL DEFAULT 0
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS activity_types (
    type_id   INTEGER PRIMARY KEY,
    type_name TEXT NOT NULL UNIQUE
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS activities (
    activity_id  INTEGER PRIMARY KEY,
    type_id      INTEGER REFERENCES activity_types(type_id),
    owner_id     INTEGER REFERENCES users(user_id),
    lead_id      INTEGER REFERENCES leads(lead_id),
    deal_id      INTEGER REFERENCES deals(deal_id),
    contact_id   INTEGER REFERENCES contacts(contact_id),
    subject      TEXT NOT NULL,
    body         TEXT,
    status       TEXT DEFAULT 'COMPLETED',
    scheduled_at TEXT,
    outcome      TEXT,
    sentiment    TEXT DEFAULT 'NEUTRAL',
    duration_min INTEGER,
    created_at   TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS tasks (
    task_id      INTEGER PRIMARY KEY,
    owner_id     INTEGER REFERENCES users(user_id),
    assigned_to  INTEGER REFERENCES users(user_id),
    lead_id      INTEGER REFERENCES leads(lead_id),
    deal_id      INTEGER REFERENCES deals(deal_id),
    contact_id   INTEGER REFERENCES contacts(contact_id),
    title        TEXT NOT NULL,
    description  TEXT,
    due_date     TEXT,
    priority     TEXT DEFAULT 'NORMAL',
    status       TEXT DEFAULT 'OPEN',
    completed_at TEXT,
    created_at   TEXT DEFAULT (datetime('now'))
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS campaigns (
    campaign_id   INTEGER PRIMARY KEY,
    owner_id      INTEGER REFERENCES users(user_id),
    campaign_name TEXT NOT NULL,
    type          TEXT DEFAULT 'EMAIL',
    status        TEXT DEFAULT 'ACTIVE',
    budget        REAL DEFAULT 0,
    spent         REAL DEFAULT 0,
    target_leads  INTEGER DEFAULT 0,
    actual_leads  INTEGER DEFAULT 0,
    start_date    TEXT,
    end_date      TEXT
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS sales_targets (
    target_id  INTEGER PRIMARY KEY,
    user_id    INTEGER NOT NULL REFERENCES users(user_id),
    year       INTEGER NOT NULL,
    month      INTEGER NOT NULL,
    target_amt REAL NOT NULL,
    achieved   REAL DEFAULT 0,
    UNIQUE(user_id, year, month)
);)");

    db_exec(R"(
CREATE TABLE IF NOT EXISTS audit_log (
    log_id     INTEGER PRIMARY KEY,
    user_id    INTEGER,
    action     TEXT,
    table_name TEXT,
    record_id  INTEGER,
    created_at TEXT DEFAULT (datetime('now'))
);)");

    // ── Seed data (only if tables are empty) ──
    auto check = db_query("SELECT COUNT(*) AS n FROM roles");
    if (check.size() > 1 && check[1][0] != "0") return; // already seeded

    db_exec("INSERT INTO roles VALUES (1,'SUPER_ADMIN'),(2,'ADMIN'),(3,'SALES_MANAGER'),(4,'SALES_REP'),(5,'READ_ONLY');");
    db_exec("INSERT INTO departments VALUES (1,'Sales'),(2,'Marketing'),(3,'Engineering'),(4,'Finance');");

    // Users — password stored as plain for demo; in production use bcrypt
    // All passwords = Admin@1234
    db_exec(R"(INSERT INTO users(role_id,dept_id,username,password_hash,first_name,last_name,email,territory,quota_monthly) VALUES
(1,1,'admin','Admin@1234','System','Admin','admin@crm.local','All India',0),
(3,1,'rahul.m','Admin@1234','Rahul','Mehta','rahul@crm.local','North India',500000),
(3,1,'priya.s','Admin@1234','Priya','Sharma','priya@crm.local','West India',400000),
(4,1,'amit.k','Admin@1234','Amit','Kumar','amit@crm.local','Delhi NCR',200000),
(4,1,'sneha.r','Admin@1234','Sneha','Rao','sneha@crm.local','South India',180000),
(4,1,'vikram.p','Admin@1234','Vikram','Pandey','vikram@crm.local','UP & Bihar',160000),
(4,1,'rohit.b','Admin@1234','Rohit','Bhatia','rohit@crm.local','Haryana',190000);)");

    db_exec(R"(INSERT INTO industries VALUES
(1,'Information Technology'),(2,'Manufacturing'),(3,'Healthcare'),
(4,'Banking & Finance'),(5,'Retail'),(6,'Education'),
(7,'Real Estate'),(8,'Automotive'),(9,'Telecommunications'),
(10,'FMCG'),(11,'Pharmaceuticals'),(12,'Logistics');)");

    db_exec(R"(INSERT INTO companies(industry_id,owner_id,company_name,website,annual_revenue,employee_count,rating,city) VALUES
(1,2,'TechNova Solutions','technova.in',15000000,320,'HOT','Delhi'),
(2,3,'Bharat Manufacturing','bharatmfg.com',85000000,650,'WARM','Ludhiana'),
(3,4,'HealthFirst Hospitals','healthfirst.in',25000000,200,'HOT','Mumbai'),
(4,5,'Apex Capital Services','apexcap.in',120000000,250,'WARM','Mumbai'),
(5,6,'Rajdhani Retail Ltd','rajdhaniretail.com',500000000,1200,'COLD','Delhi'),
(6,7,'Sunrise EduTech','sunriseedu.in',8000000,45,'HOT','Pune'),
(7,2,'Greenfield Realtors','greenfield.in',35000000,180,'WARM','Bengaluru'),
(8,3,'AutoDrive India','autodrive.in',60000000,400,'HOT','Chennai'),
(9,4,'Connex Telecom','connex.in',200000000,800,'COLD','Hyderabad'),
(10,5,'FreshBazaar FMCG','freshbazaar.in',350000000,950,'WARM','Ahmedabad'),
(11,6,'PharmaGen Labs','pharmagen.in',45000000,230,'HOT','Bengaluru'),
(12,7,'SwiftLog Logistics','swiftlog.in',30000000,310,'WARM','Delhi'),
(1,2,'CodeCraft Startup','codecraft.io',2500000,28,'HOT','Remote'),
(3,3,'CityClinic Network','cityclinic.in',12000000,90,'WARM','Jaipur'),
(4,4,'TajStay Hotels','tajstay.in',55000000,210,'HOT','Delhi');)");

    db_exec(R"(INSERT INTO contacts(company_id,owner_id,first_name,last_name,email,phone,job_title,seniority,lead_score) VALUES
(1,2,'Arun','Verma','arun@technova.in','9810100201','CTO','C_SUITE',88),
(1,2,'Deepa','Singh','deepa@technova.in','9810100202','VP Engineering','VP',72),
(2,3,'Rajesh','Gupta','rajesh@bharatmfg.com','9810100203','GM Operations','DIRECTOR',65),
(3,4,'Meera','Nair','meera@healthfirst.in','9810100204','CEO','C_SUITE',91),
(4,5,'Suresh','Agarwal','suresh@apexcap.in','9810100205','CFO','C_SUITE',80),
(5,6,'Pooja','Chawla','pooja@rajdhani.com','9810100206','Head of IT','DIRECTOR',55),
(6,7,'Vikash','Jha','vikash@sunriseedu.in','9810100207','Founder','C_SUITE',85),
(7,2,'Manish','Kapoor','manish@greenfield.in','9810100208','Director','DIRECTOR',70),
(8,3,'Sandeep','Bose','sandeep@autodrive.in','9810100209','CIO','C_SUITE',87),
(9,4,'Kavita','Menon','kavita@connex.in','9810100210','VP Technology','VP',61),
(10,5,'Pankaj','Tiwari','pankaj@freshbazaar.in','9810100211','IT Director','DIRECTOR',58),
(11,6,'Nalini','Rao','nalini@pharmagen.in','9810100212','CEO','C_SUITE',92),
(12,7,'Dhruv','Mishra','dhruv@swiftlog.in','9810100213','Head SCM','MANAGER',68),
(13,2,'Arjun','Bajaj','arjun@codecraft.io','9810100214','CTO','C_SUITE',95),
(15,3,'Sunita','Khanna','sunita@tajstay.in','9810100215','GM Technology','DIRECTOR',79);)");

    db_exec(R"(INSERT INTO lead_sources VALUES
(1,'Website Form','ONLINE'),(2,'LinkedIn','ONLINE'),(3,'Cold Call','OUTBOUND'),
(4,'Referral','REFERRAL'),(5,'Trade Show','OFFLINE'),(6,'Google Ads','ONLINE'),
(7,'Partner Program','PARTNER'),(8,'Email Campaign','ONLINE'),
(9,'Walk-In','INBOUND'),(10,'Social Media','ONLINE');)");

    db_exec(R"(INSERT INTO leads(source_id,owner_id,contact_id,company_id,lead_name,email,phone,company_name,job_title,lead_score,status,priority,budget,campaign) VALUES
(2,2,1,1,'Arun Verma - CRM Implementation','arun@technova.in','9810100201','TechNova','CTO',88,'QUALIFIED','HIGH',500000,'Q1 LinkedIn'),
(1,3,3,2,'Rajesh Gupta - ERP Upgrade','rajesh@bharatmfg.com','9810100203','Bharat Mfg','GM Operations',65,'CONTACTED','MEDIUM',300000,'Website Inbound'),
(3,4,4,3,'Dr Meera Nair - Hospital HIMS','meera@healthfirst.in','9810100204','HealthFirst','CEO',91,'QUALIFIED','URGENT',800000,'Direct Call'),
(6,5,5,4,'Suresh Agarwal - FinTech Platform','suresh@apexcap.in','9810100205','Apex Capital','CFO',80,'QUALIFIED','HIGH',600000,'Google Ads'),
(4,7,7,6,'Vikash Jha - LMS Platform','vikash@sunriseedu.in','9810100207','Sunrise EduTech','Founder',85,'QUALIFIED','HIGH',200000,'Referral'),
(2,2,9,8,'Sandeep Bose - Fleet CRM','sandeep@autodrive.in','9810100209','AutoDrive','CIO',87,'QUALIFIED','HIGH',700000,'LinkedIn'),
(1,2,14,13,'Arjun Bajaj - Startup CRM','arjun@codecraft.io','9810100214','CodeCraft','CTO',95,'QUALIFIED','URGENT',150000,'Website Form'),
(5,3,10,9,'Kavita Menon - Billing System','kavita@connex.in','9810100210','Connex Telecom','VP Tech',61,'NEW','MEDIUM',1200000,'Tech Expo'),
(4,5,12,11,'Dr Nalini - Pharma CRM','nalini@pharmagen.in','9810100212','PharmaGen','CEO',92,'QUALIFIED','URGENT',400000,'Referral'),
(6,3,15,15,'Sunita Khanna - Hotel CRM','sunita@tajstay.in','9810100215','TajStay Hotels','GM Tech',79,'CONTACTED','HIGH',350000,'Google Ads'),
(3,6,6,5,'Pooja Chawla - Retail ERP','pooja@rajdhani.com','9810100206','Rajdhani Retail','Head IT',55,'NEW','LOW',2000000,'Cold Call'),
(10,7,11,10,'Pankaj Tiwari - FMCG Analytics','pankaj@freshbazaar.in','9810100211','FreshBazaar','IT Director',58,'CONTACTED','MEDIUM',500000,'Social Media');)");

    db_exec(R"(INSERT INTO pipelines VALUES (1,'B2B Sales Pipeline',1),(2,'SME Pipeline',0);)");

    db_exec(R"(INSERT INTO pipeline_stages(pipeline_id,stage_name,stage_order,probability,is_closed_won,is_closed_lost) VALUES
(1,'Qualification',1,10,0,0),(1,'Discovery',2,25,0,0),(1,'Proposal Sent',3,40,0,0),
(1,'Demo Done',4,60,0,0),(1,'Negotiation',5,75,0,0),(1,'Contract Sent',6,85,0,0),
(1,'Closed Won',7,100,1,0),(1,'Closed Lost',8,0,0,1),
(2,'Initial Contact',1,10,0,0),(2,'Needs Assessment',2,30,0,0),
(2,'Quote Sent',3,50,0,0),(2,'Closed Won',4,100,1,0),(2,'Closed Lost',5,0,0,1);)");

    db_exec(R"(INSERT INTO products VALUES
(1,'CRM-BASIC','CRM Basic License (Annual)',24999,18,1),
(2,'CRM-PRO','CRM Professional License (Annual)',59999,18,1),
(3,'CRM-ENT','CRM Enterprise License (Annual)',149999,18,1),
(4,'ERP-HR','ERP HR Module',34999,18,1),
(5,'ERP-FIN','ERP Finance Module',44999,18,1),
(6,'CLOUD-S','Cloud Hosting Small (1yr)',9999,18,1),
(7,'CLOUD-M','Cloud Hosting Medium (1yr)',19999,18,1),
(8,'CONSULT-D','Consulting Per Day',15000,18,1),
(9,'CONSULT-H','Consulting Per Hour',2500,18,1),
(10,'AMC-BASIC','AMC Basic Package',12000,18,1),
(11,'AMC-COMP','AMC Comprehensive',29999,18,1),
(12,'TRAIN-GRP','Group Training (8hr)',8000,18,1);)");

    db_exec(R"(INSERT INTO deals(pipeline_id,stage_id,lead_id,contact_id,company_id,owner_id,deal_name,amount,probability,expected_close,deal_type,forecast_cat,next_step) VALUES
(1,5,1,1,1,2,'TechNova CRM Enterprise',449999,75,'2024-06-30','NEW_BUSINESS','COMMIT','Send final contract'),
(1,4,3,4,3,4,'HealthFirst HIMS Implementation',799000,60,'2024-07-15','NEW_BUSINESS','BEST_CASE','Schedule tech demo round 2'),
(1,6,4,5,4,5,'Apex Capital Platform Build',599000,85,'2024-05-31','NEW_BUSINESS','COMMIT','Contract with legal team'),
(1,3,5,7,6,7,'Sunrise LMS + CRM Bundle',224999,40,'2024-08-20','NEW_BUSINESS','PIPELINE','Prepare detailed proposal'),
(1,4,6,9,8,2,'AutoDrive Fleet CRM',699000,60,'2024-07-31','NEW_BUSINESS','BEST_CASE','Conduct product demo'),
(1,7,7,14,13,2,'CodeCraft Startup CRM',149999,100,'2024-04-15','NEW_BUSINESS','CLOSED',NULL),
(1,2,8,10,9,3,'Connex Telecom Billing',1199000,25,'2024-09-30','NEW_BUSINESS','PIPELINE','Send discovery questionnaire'),
(1,5,9,12,11,5,'PharmaGen CRM Pro',399999,75,'2024-06-15','NEW_BUSINESS','COMMIT','Negotiate payment terms'),
(1,3,10,15,15,2,'TajStay Hotel CRM',349000,40,'2024-08-31','NEW_BUSINESS','PIPELINE','Share case studies'),
(1,7,NULL,3,2,3,'Bharat Mfg ERP Renewal',299000,100,'2024-03-31','RENEWAL','CLOSED',NULL),
(1,8,NULL,8,7,7,'Greenfield CRM (Lost)',450000,0,'2024-04-30','NEW_BUSINESS','CLOSED','N/A');)");

    db_exec("UPDATE deals SET actual_close='2024-04-10' WHERE deal_id IN (6,10);");
    db_exec("UPDATE deals SET actual_close='2024-04-28', is_active=0 WHERE deal_id=11;");

    db_exec(R"(INSERT INTO deal_products(deal_id,product_id,quantity,unit_price,discount) VALUES
(1,3,2,149999,0),(1,11,1,29999,10),(1,12,4,8000,0),
(2,1,5,24999,0),(2,8,10,15000,0),
(3,3,3,149999,5),(3,8,15,15000,0),
(4,1,3,24999,10),(4,12,5,8000,0),
(5,3,2,149999,0),(5,7,1,19999,0),
(6,1,1,24999,0),(6,9,5,2500,20),
(8,2,2,59999,0),(8,11,1,29999,15);)");

    db_exec(R"(INSERT INTO activity_types VALUES
(1,'Call'),(2,'Email'),(3,'Meeting'),(4,'Demo'),
(5,'WhatsApp'),(6,'LinkedIn'),(7,'Site Visit'),(8,'Video Call'),(9,'Note');)");

    db_exec(R"(INSERT INTO activities(type_id,owner_id,lead_id,deal_id,contact_id,subject,status,scheduled_at,outcome,sentiment,duration_min) VALUES
(1,2,1,1,1,'Initial discovery call with Arun','COMPLETED','2024-03-10 10:00','Very positive. Wants enterprise package.','POSITIVE',35),
(3,2,1,1,1,'CRM Product Demo - TechNova','COMPLETED','2024-03-18 14:00','Full demo done. Loved automation.','POSITIVE',90),
(2,4,3,2,4,'Proposal email - HealthFirst','COMPLETED','2024-03-15 09:00','Sent 12-page proposal. Awaiting feedback.','NEUTRAL',5),
(1,4,3,2,4,'Follow-up call post proposal','COMPLETED','2024-03-22 11:00','Pricing concern raised. Need flexible payment.','NEUTRAL',25),
(3,5,4,3,5,'Contract review - Apex Capital','COMPLETED','2024-04-02 15:00','Legal review done. Minor SLA change. Almost closed.','POSITIVE',60),
(1,2,7,6,14,'Won deal call - CodeCraft','COMPLETED','2024-04-09 12:00','Arjun confirmed. PO received. Deal Won!','POSITIVE',20),
(2,3,8,7,10,'Discovery email - Connex Telecom','COMPLETED','2024-03-20 10:00','Sent questionnaire. Response awaited.','NEUTRAL',5),
(5,2,1,1,1,'WhatsApp follow-up with Arun','COMPLETED','2024-04-05 09:30','Confirmed contract receipt. Signs this week.','POSITIVE',NULL),
(4,5,9,8,12,'PharmaGen CRM Demo','COMPLETED','2024-03-28 14:00','Loves reporting module. Finalizing pricing.','POSITIVE',75),
(1,3,2,NULL,3,'Cold call - Bharat Mfg renewal','COMPLETED','2024-03-12 11:00','Rajesh confirmed renewal. Send invoice.','POSITIVE',40);)");

    db_exec(R"(INSERT INTO tasks(owner_id,assigned_to,lead_id,deal_id,contact_id,title,due_date,priority,status) VALUES
(2,2,1,1,1,'Send final contract to TechNova','2024-05-10','HIGH','OPEN'),
(4,4,3,2,4,'Address pricing objection - HealthFirst','2024-05-08','URGENT','IN_PROGRESS'),
(5,5,4,3,5,'Legal sign-off chase - Apex Capital','2024-05-07','HIGH','OPEN'),
(7,7,5,4,7,'Draft proposal for Sunrise LMS','2024-05-12','NORMAL','OPEN'),
(3,3,8,7,10,'Send discovery questionnaire - Connex','2024-05-05','NORMAL','DONE'),
(5,5,9,8,12,'Negotiate payment terms - PharmaGen','2024-05-09','HIGH','IN_PROGRESS'),
(2,2,10,9,15,'Share hotel CRM case studies','2024-05-11','NORMAL','OPEN'),
(7,7,NULL,NULL,8,'Re-engagement call - Greenfield','2024-05-15','LOW','OPEN'),
(2,4,NULL,1,1,'Upsell training sessions to TechNova','2024-06-01','LOW','OPEN');)");

    db_exec(R"(INSERT INTO campaigns(owner_id,campaign_name,type,status,budget,spent,target_leads,actual_leads,start_date,end_date) VALUES
(2,'Q1 LinkedIn B2B Push','SOCIAL','COMPLETED',50000,47500,30,22,'2024-01-15','2024-03-31'),
(3,'April Email Re-engagement','EMAIL','ACTIVE',15000,9800,50,31,'2024-04-01','2024-04-30'),
(5,'Google Ads - CRM Keywords','EMAIL','ACTIVE',80000,54000,40,18,'2024-03-01','2024-05-31'),
(2,'Tech Expo Bangalore 2024','EVENT','COMPLETED',200000,195000,50,35,'2024-02-10','2024-02-12');)");

    db_exec(R"(INSERT INTO sales_targets(user_id,year,month,target_amt,achieved) VALUES
(2,2024,4,500000,449999),(2,2024,5,500000,0),
(3,2024,4,400000,299000),(3,2024,5,400000,0),
(4,2024,4,200000,399999),(4,2024,5,200000,0),
(5,2024,4,180000,0),(7,2024,4,170000,0);)");
}

// ============================================================
//  AUTH MODULE
// ============================================================

Session g_session;

bool do_login() {
    UI::header("CRM LOGIN  —  Sales Pipeline System", C::MG);
    std::cout << C::GY << "  " << UI::timestamp() << C::R << "\n\n";

    for (int attempt = 1; attempt <= 3; ++attempt) {
        std::string uname = UI::input("Username");
        std::string pass  = UI::input("Password");

        auto rows = db_query(
            "SELECT u.user_id, u.role_id, u.username, u.first_name, u.last_name, "
            "u.territory, u.quota_monthly, u.password_hash, u.is_active, r.role_name "
            "FROM users u JOIN roles r ON u.role_id=r.role_id "
            "WHERE u.username=? LIMIT 1",
            {uname}
        );

        if (rows.size() < 2) {
            UI::err("User not found. Attempt " + std::to_string(attempt) + "/3");
            continue;
        }
        auto cm = col_map(rows[0]);
        auto& r = rows[1];

        if (r[cm["is_active"]] == "0") {
            UI::err("Account disabled.");
            return false;
        }
        if (r[cm["password_hash"]] != pass) {
            UI::err("Wrong password. Attempt " + std::to_string(attempt) + "/3");
            continue;
        }

        g_session.logged_in = true;
        g_session.user_id   = std::stoi(r[cm["user_id"]]);
        g_session.role_id   = std::stoi(r[cm["role_id"]]);
        g_session.username  = r[cm["username"]];
        g_session.full_name = r[cm["first_name"]] + " " + r[cm["last_name"]];
        g_session.territory = r[cm["territory"]];

        db_run("UPDATE users SET last_login=datetime('now') WHERE user_id=?",
               {std::to_string(g_session.user_id)});
        db_run("INSERT INTO audit_log(user_id,action,table_name) VALUES(?,?,?)",
               {std::to_string(g_session.user_id), "LOGIN", "users"});

        UI::ok("Welcome, " + g_session.full_name + "!");
        std::cout << "  " << C::GY << "Role: " << C::CY << r[cm["role_name"]]
                  << C::GY << "  Territory: " << C::CY << g_session.territory << C::R << "\n";
        UI::pause();
        return true;
    }
    UI::err("Too many failed attempts.");
    return false;
}

// ============================================================
//  DASHBOARD MODULE
// ============================================================

void show_dashboard() {
    UI::header("SALES DASHBOARD", C::CY);
    std::string uid = std::to_string(g_session.user_id);

    // KPIs
    auto kLeads  = db_query("SELECT COUNT(*) FROM leads WHERE status NOT IN ('CONVERTED','JUNK')");
    auto kQual   = db_query("SELECT COUNT(*) FROM leads WHERE status='QUALIFIED'");
    auto kDeals  = db_query("SELECT COUNT(*), COALESCE(SUM(amount),0) FROM deals WHERE is_active=1");
    auto kWon    = db_query("SELECT COUNT(*), COALESCE(SUM(d.amount),0) FROM deals d JOIN pipeline_stages ps ON d.stage_id=ps.stage_id WHERE ps.is_closed_won=1");
    auto kTasks  = db_query("SELECT COUNT(*) FROM tasks WHERE status IN ('OPEN','IN_PROGRESS') AND (owner_id=? OR assigned_to=?)", {uid, uid});

    auto v = [](const Table& t) { return (t.size()>1 ? t[1][0] : "0"); };
    auto v2= [](const Table& t) { return (t.size()>1 && t[0].size()>1 ? t[1][1] : "0"); };

    UI::line('=', 80);
    std::cout << C::B;
    std::cout << "  Active Leads: " << C::CY << v(kLeads) << C::R
              << C::GY << "  |  " << C::R
              << "  Qualified: " << C::GN << v(kQual) << C::R
              << C::GY << "  |  " << C::R
              << "  Active Deals: " << C::YL << v(kDeals) << C::R << "\n";
    std::cout << "  Pipeline Value: " << C::GN << "Rs." << v2(kDeals) << C::R
              << C::GY << "  |  " << C::R
              << "  Revenue (Won): " << C::MG << "Rs." << v2(kWon) << C::R
              << C::GY << "  |  " << C::R
              << "  Open Tasks: " << C::RD << v(kTasks) << C::R << "\n";
    UI::line('=', 80);

    // Pipeline funnel
    std::cout << "\n  " << C::B << C::YL << "PIPELINE FUNNEL:" << C::R << "\n";
    auto funnel = db_query(
        "SELECT ps.stage_name, ps.probability, COUNT(d.deal_id) AS deals, "
        "COALESCE(SUM(d.amount),0) AS value "
        "FROM pipeline_stages ps "
        "LEFT JOIN deals d ON d.stage_id=ps.stage_id AND d.is_active=1 "
        "WHERE ps.is_closed_won=0 AND ps.is_closed_lost=0 AND ps.pipeline_id=1 "
        "GROUP BY ps.stage_id ORDER BY ps.stage_order"
    );
    if (funnel.size() > 1) {
        auto cm = col_map(funnel[0]);
        for (int i = 1; i < (int)funnel.size(); ++i) {
            int prob = std::stoi(funnel[i][cm["probability"]]);
            int bar  = prob / 5;
            std::cout << "  " << C::CY << std::setw(18) << std::left << funnel[i][cm["stage_name"]]
                      << C::GN << std::string(bar,'#') << C::GY << std::string(20-bar,'-')
                      << C::R << "  " << funnel[i][cm["deals"]] << " deals"
                      << C::GY << "  Rs." << funnel[i][cm["value"]] << C::R << "\n";
        }
    }

    // My tasks
    std::cout << "\n  " << C::B << C::RD << "YOUR OPEN TASKS:" << C::R << "\n";
    auto tasks = db_query(
        "SELECT task_id, title, due_date, priority, status FROM tasks "
        "WHERE status IN ('OPEN','IN_PROGRESS') AND (owner_id=? OR assigned_to=?) "
        "ORDER BY due_date ASC LIMIT 5",
        {uid, uid}
    );
    UI::table(tasks, 5);

    UI::pause();
}

// ============================================================
//  LEAD MODULE
// ============================================================

void leads_menu() {
    while (true) {
        UI::header("LEAD MANAGEMENT", C::YL);
        UI::mitem(1, "View All Leads",        "filter by status");
        UI::mitem(2, "Add New Lead",           "capture new prospect");
        UI::mitem(3, "Search Leads",           "by name/email/company");
        UI::mitem(4, "Update Lead Status",     "qualify/contact/convert");
        UI::mitem(5, "Update Lead Score",      "0-100 scoring");
        UI::mitem(6, "Convert Lead to Deal",   "move to pipeline");
        UI::mitem(7, "Source Analytics",       "best performing channels");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 7);

        if (ch == 0) return;

        if (ch == 1) {
            UI::header("ALL LEADS");
            std::cout << "  Filter: ALL / NEW / CONTACTED / QUALIFIED (Enter=ALL): ";
            std::string f; std::getline(std::cin, f);
            std::string where = f.empty() || f=="ALL" ? "" : " AND l.status='" + f + "'";
            auto rows = db_query(
                "SELECT l.lead_id, l.lead_name, l.company_name, l.lead_score, "
                "l.status, l.priority, l.budget, ls.source_name, "
                "(u.first_name||' '||u.last_name) AS owner "
                "FROM leads l "
                "LEFT JOIN lead_sources ls ON l.source_id=ls.source_id "
                "LEFT JOIN users u ON l.owner_id=u.user_id "
                "WHERE 1=1" + where + " ORDER BY l.lead_score DESC LIMIT 50"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("ADD NEW LEAD", C::GN);
            std::string name    = UI::input("Lead Name");
            std::string email   = UI::input("Email", false);
            std::string phone   = UI::input("Phone", false);
            std::string company = UI::input("Company Name", false);
            std::string title   = UI::input("Job Title", false);
            std::string notes   = UI::input("Notes", false);

            auto src = db_query("SELECT source_id, source_name FROM lead_sources ORDER BY source_id");
            std::cout << "\n";
            for (int i=1;i<(int)src.size();++i)
                std::cout << "  " << C::YL << src[i][0] << C::R << ". " << src[i][1] << "\n";
            int srcId = UI::inputInt("Source ID", 1, 99);

            int score = UI::inputInt("Lead Score (0-100)", 0, 100);
            std::cout << "  Priorities: LOW / MEDIUM / HIGH / URGENT\n";
            std::string priority = UI::input("Priority");
            double budget = 0;
            std::string bs = UI::input("Budget (Rs., 0=unknown)", false);
            if (!bs.empty()) try { budget = std::stod(bs); } catch (...) {}
            std::string campaign = UI::input("Campaign (optional)", false);

            db_run(
                "INSERT INTO leads(source_id,owner_id,lead_name,email,phone,company_name,"
                "job_title,lead_score,status,priority,budget,campaign,notes) "
                "VALUES(?,?,?,?,?,?,?,?,'NEW',?,?,?,?)",
                {std::to_string(srcId), std::to_string(g_session.user_id),
                 name, email, phone, company, title,
                 std::to_string(score), priority,
                 std::to_string((long long)budget), campaign, notes}
            );
            UI::ok("Lead created! ID: " + std::to_string(db_last_id()));
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("SEARCH LEADS");
            std::string kw = UI::input("Keyword");
            auto rows = db_query(
                "SELECT lead_id, lead_name, email, company_name, status, lead_score "
                "FROM leads WHERE lead_name LIKE ? OR email LIKE ? OR company_name LIKE ? "
                "ORDER BY lead_score DESC LIMIT 30",
                {"%"+kw+"%", "%"+kw+"%", "%"+kw+"%"}
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("UPDATE LEAD STATUS");
            int id = UI::inputInt("Lead ID");
            auto rows = db_query("SELECT lead_name, status FROM leads WHERE lead_id=?", {std::to_string(id)});
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            UI::info("Lead",    rows[1][0]);
            UI::info("Current", rows[1][1], C::YL);
            std::cout << "  Statuses: NEW / CONTACTED / QUALIFIED / UNQUALIFIED / CONVERTED / JUNK\n";
            std::string ns = UI::input("New Status");
            db_run("UPDATE leads SET status=? WHERE lead_id=?", {ns, std::to_string(id)});
            UI::ok("Status updated.");
            UI::pause();
        }

        else if (ch == 5) {
            UI::header("UPDATE LEAD SCORE");
            int id    = UI::inputInt("Lead ID");
            int score = UI::inputInt("New Score (0-100)", 0, 100);
            db_run("UPDATE leads SET lead_score=? WHERE lead_id=?",
                   {std::to_string(score), std::to_string(id)});
            UI::ok("Score updated to " + std::to_string(score));
            UI::pause();
        }

        else if (ch == 6) {
            UI::header("CONVERT LEAD TO DEAL", C::GN);
            int leadId = UI::inputInt("Lead ID");
            auto rows = db_query(
                "SELECT lead_id, lead_name, company_name, budget, is_converted, "
                "contact_id, company_id, owner_id FROM leads WHERE lead_id=?",
                {std::to_string(leadId)}
            );
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            auto cm = col_map(rows[0]);
            auto& r = rows[1];
            if (r[cm["is_converted"]] == "1") { UI::err("Already converted."); UI::pause(); continue; }

            UI::info("Lead",    r[cm["lead_name"]]);
            UI::info("Company", r[cm["company_name"]]);
            UI::info("Budget",  "Rs."+r[cm["budget"]]);

            std::string dealName  = UI::input("Deal Name");
            double amount         = UI::inputDouble("Deal Amount (Rs.)");
            std::string closeDate = UI::input("Expected Close (YYYY-MM-DD)");
            int prob              = UI::inputInt("Probability %", 0, 100);

            auto stages = db_query(
                "SELECT ps.stage_id, ps.stage_name FROM pipeline_stages ps "
                "WHERE ps.pipeline_id=1 AND ps.is_closed_won=0 AND ps.is_closed_lost=0 ORDER BY ps.stage_order"
            );
            std::cout << "\n";
            for (int i=1;i<(int)stages.size();++i)
                std::cout << "  " << C::YL << stages[i][0] << C::R << ". " << stages[i][1] << "\n";
            int stageId = UI::inputInt("Stage ID", 1, 99);

            db_run("BEGIN;");
            int ok1 = db_run(
                "INSERT INTO deals(pipeline_id,stage_id,lead_id,contact_id,company_id,owner_id,"
                "deal_name,amount,probability,expected_close) VALUES(1,?,?,?,?,?,?,?,?,?)",
                {std::to_string(stageId), std::to_string(leadId),
                 r[cm["contact_id"]], r[cm["company_id"]], r[cm["owner_id"]],
                 dealName, std::to_string(amount), std::to_string(prob), closeDate}
            );
            int ok2 = db_run(
                "UPDATE leads SET is_converted=1, converted_at=datetime('now'), status='CONVERTED' WHERE lead_id=?",
                {std::to_string(leadId)}
            );
            if (ok1 >= 0 && ok2 >= 0) {
                db_run("COMMIT;");
                UI::ok("Deal created! ID: " + std::to_string(db_last_id()));
            } else {
                db_run("ROLLBACK;");
                UI::err("Conversion failed.");
            }
            UI::pause();
        }

        else if (ch == 7) {
            UI::header("LEAD SOURCE ANALYTICS");
            auto rows = db_query(
                "SELECT ls.source_name, COUNT(l.lead_id) AS total, "
                "SUM(l.is_converted) AS converted, "
                "CAST(ROUND(100.0*SUM(l.is_converted)/MAX(1,COUNT(l.lead_id)),1) AS TEXT) AS conv_pct, "
                "CAST(ROUND(AVG(l.lead_score),1) AS TEXT) AS avg_score "
                "FROM leads l JOIN lead_sources ls ON l.source_id=ls.source_id "
                "GROUP BY ls.source_id ORDER BY converted DESC"
            );
            UI::table(rows);
            UI::pause();
        }
    }
}

// ============================================================
//  DEAL MODULE
// ============================================================

void deals_menu() {
    while (true) {
        UI::header("DEAL MANAGEMENT", C::GN);
        UI::mitem(1, "View Pipeline",         "active deals by stage");
        UI::mitem(2, "Deal Details",          "full card + stage history");
        UI::mitem(3, "Move Deal Stage",       "advance pipeline stage");
        UI::mitem(4, "Update Deal",           "amount / probability / next step");
        UI::mitem(5, "Close Deal (Won/Lost)", "mark final outcome");
        UI::mitem(6, "Add Product to Deal",   "attach product");
        UI::mitem(7, "Revenue Report",        "won deals by month");
        UI::mitem(8, "Forecast Report",       "weighted pipeline");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 8);
        if (ch == 0) return;

        if (ch == 1) {
            UI::header("PIPELINE VIEW");
            auto rows = db_query(
                "SELECT d.deal_id, d.deal_name, ps.stage_name, "
                "CAST(d.amount AS TEXT) AS amount, "
                "CAST(d.probability AS TEXT) AS prob, "
                "d.expected_close, d.forecast_cat, "
                "(u.first_name||' '||u.last_name) AS owner, "
                "co.company_name "
                "FROM deals d "
                "JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "LEFT JOIN users u ON d.owner_id=u.user_id "
                "LEFT JOIN companies co ON d.company_id=co.company_id "
                "WHERE d.is_active=1 ORDER BY d.probability DESC, d.amount DESC"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("DEAL DETAILS");
            int id = UI::inputInt("Deal ID");
            auto rows = db_query(
                "SELECT d.deal_id, d.deal_name, ps.stage_name, p.pipeline_name, "
                "CAST(d.amount AS TEXT) AS amount, CAST(d.probability AS TEXT) AS prob, "
                "CAST(ROUND(d.amount*d.probability/100.0,0) AS TEXT) AS weighted, "
                "d.expected_close, d.forecast_cat, d.deal_type, d.next_step, "
                "(u.first_name||' '||u.last_name) AS owner, co.company_name, "
                "(c.first_name||' '||c.last_name) AS contact "
                "FROM deals d "
                "JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "JOIN pipelines p ON d.pipeline_id=p.pipeline_id "
                "LEFT JOIN users u ON d.owner_id=u.user_id "
                "LEFT JOIN companies co ON d.company_id=co.company_id "
                "LEFT JOIN contacts c ON d.contact_id=c.contact_id "
                "WHERE d.deal_id=?",
                {std::to_string(id)}
            );
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            auto cm = col_map(rows[0]);
            auto& r = rows[1];
            UI::line();
            UI::info("Deal Name",      r[cm["deal_name"]], C::CY);
            UI::info("Stage",          r[cm["stage_name"]], C::GN);
            UI::info("Pipeline",       r[cm["pipeline_name"]]);
            UI::info("Owner",          r[cm["owner"]], C::YL);
            UI::info("Company",        r[cm["company_name"]]);
            UI::info("Contact",        r[cm["contact"]]);
            UI::info("Amount",         "Rs."+r[cm["amount"]], C::GN);
            UI::info("Probability",    r[cm["prob"]]+"%");
            UI::info("Weighted Value", "Rs."+r[cm["weighted"]], C::MG);
            UI::info("Forecast",       r[cm["forecast_cat"]]);
            UI::info("Expected Close", r[cm["expected_close"]], C::RD);
            UI::info("Next Step",      r[cm["next_step"]]);
            UI::line();

            auto prods = db_query(
                "SELECT p.product_name, dp.quantity, dp.unit_price, dp.discount, "
                "CAST(ROUND(dp.quantity*dp.unit_price*(1-dp.discount/100.0),0) AS TEXT) AS line_total "
                "FROM deal_products dp JOIN products p ON dp.product_id=p.product_id WHERE dp.deal_id=?",
                {std::to_string(id)}
            );
            std::cout << "\n  " << C::B << "Products:\n" << C::R;
            UI::table(prods);

            auto hist = db_query(
                "SELECT h.from_stage, h.to_stage, (u.first_name||' '||u.last_name) AS changed_by, h.changed_at "
                "FROM deal_stage_history h LEFT JOIN users u ON h.changed_by=u.user_id "
                "WHERE h.deal_id=? ORDER BY h.changed_at",
                {std::to_string(id)}
            );
            std::cout << "\n  " << C::B << "Stage History:\n" << C::R;
            UI::table(hist);
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("MOVE DEAL STAGE");
            int dealId = UI::inputInt("Deal ID");
            auto cur = db_query("SELECT stage_id, pipeline_id FROM deals WHERE deal_id=?", {std::to_string(dealId)});
            if (cur.size() < 2) { UI::err("Deal not found."); UI::pause(); continue; }
            std::string pipId = cur[1][1];
            int oldStage = std::stoi(cur[1][0]);

            auto stages = db_query(
                "SELECT stage_id, stage_name, probability FROM pipeline_stages "
                "WHERE pipeline_id=? ORDER BY stage_order",
                {pipId}
            );
            for (int i=1;i<(int)stages.size();++i)
                std::cout << "  " << C::YL << stages[i][0] << C::R << ". "
                          << stages[i][1] << " (" << stages[i][2] << "%)\n";
            int newStage = UI::inputInt("New Stage ID");

            db_run("BEGIN;");
            db_run("UPDATE deals SET stage_id=? WHERE deal_id=?",
                   {std::to_string(newStage), std::to_string(dealId)});
            db_run("INSERT INTO deal_stage_history(deal_id,from_stage,to_stage,changed_by) VALUES(?,?,?,?)",
                   {std::to_string(dealId), std::to_string(oldStage),
                    std::to_string(newStage), std::to_string(g_session.user_id)});
            db_run("COMMIT;");
            UI::ok("Deal moved to stage " + std::to_string(newStage));
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("UPDATE DEAL");
            int id = UI::inputInt("Deal ID");
            auto rows = db_query("SELECT deal_name,amount,probability,expected_close,next_step,forecast_cat FROM deals WHERE deal_id=?",
                                 {std::to_string(id)});
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            auto& r = rows[1];
            UI::info("Current Name",   r[0]);
            UI::info("Amount",         "Rs."+r[1]);
            UI::info("Probability",    r[2]+"%");

            auto ine = [](const std::string& p, const std::string& cur) {
                std::cout << "  " << C::CY << "> " << p << " [" << cur << "]: " << C::R;
                std::string v; std::getline(std::cin, v);
                return v.empty() ? cur : v;
            };
            std::string name  = ine("Deal Name",     r[0]);
            std::string amt   = ine("Amount",        r[1]);
            std::string prob  = ine("Probability %", r[2]);
            std::string close = ine("Expected Close",r[3]);
            std::string next  = ine("Next Step",     r[4]);
            std::string fcat  = ine("Forecast Cat",  r[5]);

            db_run("UPDATE deals SET deal_name=?,amount=?,probability=?,expected_close=?,next_step=?,forecast_cat=? WHERE deal_id=?",
                   {name, amt, prob, close, next, fcat, std::to_string(id)});
            UI::ok("Deal updated.");
            UI::pause();
        }

        else if (ch == 5) {
            UI::header("CLOSE DEAL");
            int id = UI::inputInt("Deal ID");
            std::cout << "  [1] Closed Won    [2] Closed Lost\n";
            int outcome = UI::inputInt("Select", 1, 2);

            auto stages = db_query(
                "SELECT ps.stage_id FROM pipeline_stages ps "
                "JOIN deals d ON d.pipeline_id=ps.pipeline_id "
                "WHERE d.deal_id=? AND " +
                std::string(outcome==1 ? "ps.is_closed_won=1" : "ps.is_closed_lost=1") +
                " LIMIT 1",
                {std::to_string(id)}
            );
            if (stages.size() < 2) { UI::err("Stage not found."); UI::pause(); continue; }
            int stageId = std::stoi(stages[1][0]);

            auto cur = db_query("SELECT stage_id, amount, owner_id FROM deals WHERE deal_id=?", {std::to_string(id)});
            if (cur.size() < 2) { UI::err("Deal not found."); UI::pause(); continue; }
            int oldStage = std::stoi(cur[1][0]);

            std::string lostReason;
            if (outcome == 2) lostReason = UI::input("Lost Reason", false);

            db_run("BEGIN;");
            db_run("UPDATE deals SET stage_id=?, actual_close=date('now'), lost_reason=?, forecast_cat='CLOSED' WHERE deal_id=?",
                   {std::to_string(stageId), lostReason, std::to_string(id)});
            db_run("INSERT INTO deal_stage_history(deal_id,from_stage,to_stage,changed_by) VALUES(?,?,?,?)",
                   {std::to_string(id), std::to_string(oldStage),
                    std::to_string(stageId), std::to_string(g_session.user_id)});
            if (outcome == 1) {
                // Update quota
                auto now_ym = UI::today();
                std::string yr  = now_ym.substr(0,4);
                std::string mon = now_ym.substr(5,2);
                db_run("UPDATE sales_targets SET achieved=achieved+? WHERE user_id=? AND year=? AND month=?",
                       {cur[1][1], cur[1][2], yr, mon});
            }
            db_run("COMMIT;");
            UI::ok(outcome==1 ? "Deal marked WON!" : "Deal marked Lost.");
            UI::pause();
        }

        else if (ch == 6) {
            UI::header("ADD PRODUCT TO DEAL");
            int dealId = UI::inputInt("Deal ID");
            auto prods = db_query("SELECT product_id, product_code, product_name, unit_price FROM products WHERE is_active=1");
            for (int i=1;i<(int)prods.size();++i)
                std::cout << "  " << C::YL << prods[i][0] << C::R << ". " << prods[i][2] << "  Rs." << prods[i][3] << "\n";
            int prodId  = UI::inputInt("Product ID");
            double qty  = UI::inputDouble("Quantity");
            double price= UI::inputDouble("Unit Price (Rs.)");
            double disc = UI::inputDouble("Discount %");
            db_run("INSERT INTO deal_products(deal_id,product_id,quantity,unit_price,discount) VALUES(?,?,?,?,?)",
                   {std::to_string(dealId), std::to_string(prodId),
                    std::to_string(qty), std::to_string(price), std::to_string(disc)});
            UI::ok("Product added.");
            UI::pause();
        }

        else if (ch == 7) {
            UI::header("MONTHLY REVENUE REPORT");
            auto rows = db_query(
                "SELECT strftime('%Y',d.actual_close) AS yr, strftime('%m',d.actual_close) AS mo, "
                "COUNT(*) AS deals_closed, CAST(SUM(d.amount) AS TEXT) AS revenue, "
                "CAST(ROUND(AVG(d.amount),0) AS TEXT) AS avg_deal "
                "FROM deals d JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "WHERE ps.is_closed_won=1 AND d.actual_close IS NOT NULL "
                "GROUP BY yr, mo ORDER BY yr DESC, mo DESC"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 8) {
            UI::header("FORECAST REPORT");
            auto rows = db_query(
                "SELECT forecast_cat, COUNT(*) AS deals, "
                "CAST(SUM(amount) AS TEXT) AS total_value, "
                "CAST(ROUND(SUM(amount*probability/100.0),0) AS TEXT) AS weighted "
                "FROM deals WHERE is_active=1 GROUP BY forecast_cat"
            );
            UI::table(rows);
            UI::pause();
        }
    }
}

// ============================================================
//  CONTACT MODULE
// ============================================================

void contacts_menu() {
    while (true) {
        UI::header("CONTACT MANAGEMENT", C::BL);
        UI::mitem(1, "View All Contacts", "sorted by lead score");
        UI::mitem(2, "Add Contact",       "new contact record");
        UI::mitem(3, "Search Contacts",   "by name/email");
        UI::mitem(4, "Contact Details",   "profile + activities");
        UI::mitem(5, "Update Contact",    "edit fields");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 5);
        if (ch == 0) return;

        if (ch == 1) {
            UI::header("ALL CONTACTS");
            auto rows = db_query(
                "SELECT c.contact_id, (c.first_name||' '||COALESCE(c.last_name,'')) AS name, "
                "c.email, c.phone, c.job_title, co.company_name, c.seniority, c.lead_score, c.status "
                "FROM contacts c LEFT JOIN companies co ON c.company_id=co.company_id "
                "ORDER BY c.lead_score DESC LIMIT 100"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("ADD CONTACT", C::GN);
            std::string fn    = UI::input("First Name");
            std::string ln    = UI::input("Last Name", false);
            std::string email = UI::input("Email", false);
            std::string phone = UI::input("Phone", false);
            std::string title = UI::input("Job Title", false);
            std::cout << "  Seniority: C_SUITE / VP / DIRECTOR / MANAGER / INDIVIDUAL / OTHER\n";
            std::string senior = UI::input("Seniority", false);
            if (senior.empty()) senior = "OTHER";

            auto cos = db_query("SELECT company_id, company_name FROM companies ORDER BY company_name LIMIT 20");
            for (int i=1;i<(int)cos.size();++i)
                std::cout << "  " << C::YL << cos[i][0] << C::R << ". " << cos[i][1] << "\n";
            std::string coStr = UI::input("Company ID (0=none)", false);
            std::string coParam = (coStr.empty() || coStr=="0") ? "NULL" : coStr;

            db_run(
                "INSERT INTO contacts(company_id,owner_id,first_name,last_name,email,phone,job_title,seniority) "
                "VALUES(NULLIF(?,'NULL'),?,?,?,?,?,?,?)",
                {coParam, std::to_string(g_session.user_id), fn, ln, email, phone, title, senior}
            );
            UI::ok("Contact created! ID: " + std::to_string(db_last_id()));
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("SEARCH CONTACTS");
            std::string kw = UI::input("Keyword");
            auto rows = db_query(
                "SELECT contact_id, (first_name||' '||COALESCE(last_name,'')) AS name, "
                "email, job_title, lead_score FROM contacts "
                "WHERE first_name LIKE ? OR last_name LIKE ? OR email LIKE ? LIMIT 30",
                {"%"+kw+"%", "%"+kw+"%", "%"+kw+"%"}
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("CONTACT DETAILS");
            int id = UI::inputInt("Contact ID");
            auto rows = db_query(
                "SELECT c.contact_id, (c.first_name||' '||COALESCE(c.last_name,'')) AS name, "
                "c.email, c.phone, c.job_title, c.seniority, co.company_name, "
                "c.lead_score, c.status, c.notes "
                "FROM contacts c LEFT JOIN companies co ON c.company_id=co.company_id "
                "WHERE c.contact_id=?",
                {std::to_string(id)}
            );
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            auto cm = col_map(rows[0]);
            auto& r = rows[1];
            UI::line();
            UI::info("Name",       r[cm["name"]], C::CY);
            UI::info("Email",      r[cm["email"]]);
            UI::info("Phone",      r[cm["phone"]]);
            UI::info("Job Title",  r[cm["job_title"]], C::YL);
            UI::info("Seniority",  r[cm["seniority"]]);
            UI::info("Company",    r[cm["company_name"]], C::GN);
            UI::info("Lead Score", r[cm["lead_score"]], C::MG);
            UI::info("Status",     r[cm["status"]]);
            UI::line();

            auto acts = db_query(
                "SELECT at.type_name, a.subject, a.status, a.scheduled_at, a.sentiment "
                "FROM activities a JOIN activity_types at ON a.type_id=at.type_id "
                "WHERE a.contact_id=? ORDER BY a.scheduled_at DESC LIMIT 10",
                {std::to_string(id)}
            );
            std::cout << "\n  " << C::B << "Activity History:\n" << C::R;
            UI::table(acts);
            UI::pause();
        }

        else if (ch == 5) {
            UI::header("UPDATE CONTACT");
            int id = UI::inputInt("Contact ID");
            std::string email  = UI::input("New Email (Enter=skip)", false);
            std::string phone  = UI::input("New Phone (Enter=skip)", false);
            std::string title  = UI::input("New Job Title (Enter=skip)", false);
            std::string status = UI::input("Status [ACTIVE/INACTIVE] (Enter=skip)", false);

            std::string sql = "UPDATE contacts SET contact_id=contact_id";
            std::vector<std::string> params;
            if (!email.empty())  { sql += ",email=?";     params.push_back(email);  }
            if (!phone.empty())  { sql += ",phone=?";     params.push_back(phone);  }
            if (!title.empty())  { sql += ",job_title=?"; params.push_back(title);  }
            if (!status.empty()) { sql += ",status=?";    params.push_back(status); }
            sql += " WHERE contact_id=?";
            params.push_back(std::to_string(id));
            db_run(sql, params);
            UI::ok("Contact updated.");
            UI::pause();
        }
    }
}

// ============================================================
//  ACTIVITY MODULE
// ============================================================

void activities_menu() {
    while (true) {
        UI::header("ACTIVITY LOG", C::MG);
        UI::mitem(1, "Log Activity",      "call/email/meeting/demo");
        UI::mitem(2, "My Activities",     "your logged activities");
        UI::mitem(3, "Team Activity Feed","all team activities");
        UI::mitem(4, "Activity Analytics","by type and sentiment");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 4);
        if (ch == 0) return;

        if (ch == 1) {
            UI::header("LOG ACTIVITY", C::GN);
            auto types = db_query("SELECT type_id, type_name FROM activity_types ORDER BY type_id");
            for (int i=1;i<(int)types.size();++i)
                std::cout << "  " << C::YL << types[i][0] << C::R << ". " << types[i][1] << "\n";
            int typeId = UI::inputInt("Type ID");

            std::string subject   = UI::input("Subject");
            std::string body      = UI::input("Notes/Description", false);
            std::string status    = UI::input("Status [PLANNED/COMPLETED/CANCELLED]");
            std::string sched     = UI::input("Scheduled At (YYYY-MM-DD HH:MM)", false);
            if (sched.empty()) sched = UI::today() + " 10:00";
            std::string outcome   = UI::input("Outcome/Result", false);
            std::string sentiment = UI::input("Sentiment [POSITIVE/NEUTRAL/NEGATIVE]", false);
            if (sentiment.empty()) sentiment = "NEUTRAL";
            std::string durStr    = UI::input("Duration minutes (0=N/A)", false);
            std::string leadId    = UI::input("Lead ID (0=none)", false);
            std::string dealId    = UI::input("Deal ID (0=none)", false);
            std::string contactId = UI::input("Contact ID (0=none)", false);

            auto nz = [](const std::string& s) { return (s.empty()||s=="0") ? "NULL" : s; };
            db_run(
                "INSERT INTO activities(type_id,owner_id,lead_id,deal_id,contact_id,"
                "subject,body,status,scheduled_at,outcome,sentiment,duration_min) "
                "VALUES(?,?,NULLIF(?,'NULL'),NULLIF(?,'NULL'),NULLIF(?,'NULL'),?,?,?,?,?,?,NULLIF(?,'NULL'))",
                {std::to_string(typeId), std::to_string(g_session.user_id),
                 nz(leadId), nz(dealId), nz(contactId),
                 subject, body, status, sched, outcome, sentiment,
                 durStr.empty()?"0":durStr}
            );
            UI::ok("Activity logged.");
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("MY ACTIVITIES");
            auto rows = db_query(
                "SELECT a.activity_id, at.type_name, a.subject, a.status, a.scheduled_at, a.sentiment "
                "FROM activities a JOIN activity_types at ON a.type_id=at.type_id "
                "WHERE a.owner_id=? ORDER BY a.scheduled_at DESC LIMIT 50",
                {std::to_string(g_session.user_id)}
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("TEAM ACTIVITY FEED");
            auto rows = db_query(
                "SELECT (u.first_name||' '||u.last_name) AS rep, at.type_name, "
                "a.subject, a.status, a.scheduled_at, a.sentiment "
                "FROM activities a "
                "JOIN activity_types at ON a.type_id=at.type_id "
                "JOIN users u ON a.owner_id=u.user_id "
                "ORDER BY a.created_at DESC LIMIT 50"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("ACTIVITY ANALYTICS");
            auto rows = db_query(
                "SELECT at.type_name, COUNT(*) AS total, "
                "SUM(CASE WHEN a.status='COMPLETED' THEN 1 ELSE 0 END) AS completed, "
                "SUM(CASE WHEN a.sentiment='POSITIVE' THEN 1 ELSE 0 END) AS positive, "
                "CAST(ROUND(AVG(a.duration_min),0) AS TEXT) AS avg_min "
                "FROM activities a JOIN activity_types at ON a.type_id=at.type_id "
                "GROUP BY at.type_id ORDER BY total DESC"
            );
            UI::table(rows);
            UI::pause();
        }
    }
}

// ============================================================
//  TASK MODULE
// ============================================================

void tasks_menu() {
    while (true) {
        UI::header("TASK MANAGEMENT", C::RD);
        UI::mitem(1, "My Open Tasks",  "sorted by due date");
        UI::mitem(2, "Create Task",    "new to-do / follow-up");
        UI::mitem(3, "Complete Task",  "mark task done");
        UI::mitem(4, "All Team Tasks", "overdue and upcoming");
        UI::mitem(5, "Update Task",    "change priority/status");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 5);
        if (ch == 0) return;
        std::string uid = std::to_string(g_session.user_id);

        if (ch == 1) {
            UI::header("MY OPEN TASKS");
            auto rows = db_query(
                "SELECT task_id, title, due_date, priority, status, "
                "CASE WHEN due_date < date('now') AND status!='DONE' THEN 'OVERDUE' ELSE '' END AS flag "
                "FROM tasks WHERE status IN ('OPEN','IN_PROGRESS') "
                "AND (owner_id=? OR assigned_to=?) ORDER BY due_date ASC LIMIT 50",
                {uid, uid}
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("CREATE TASK", C::GN);
            std::string title    = UI::input("Task Title");
            std::string desc     = UI::input("Description", false);
            std::string due      = UI::input("Due Date (YYYY-MM-DD)");
            std::cout << "  Priority: LOW / NORMAL / HIGH / URGENT\n";
            std::string priority = UI::input("Priority");
            std::string assignTo = UI::input("Assign to User ID (Enter=yourself)", false);
            if (assignTo.empty()) assignTo = uid;
            std::string dealId    = UI::input("Deal ID (optional)", false);
            std::string contactId = UI::input("Contact ID (optional)", false);

            db_run(
                "INSERT INTO tasks(owner_id,assigned_to,deal_id,contact_id,title,description,due_date,priority) "
                "VALUES(?,?,NULLIF(?,''),NULLIF(?,''),?,?,?,?)",
                {uid, assignTo, dealId, contactId, title, desc, due, priority}
            );
            UI::ok("Task created! ID: " + std::to_string(db_last_id()));
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("COMPLETE TASK");
            int id = UI::inputInt("Task ID");
            db_run("UPDATE tasks SET status='DONE', completed_at=datetime('now') WHERE task_id=?",
                   {std::to_string(id)});
            UI::ok("Task marked DONE!");
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("ALL TEAM TASKS");
            auto rows = db_query(
                "SELECT t.task_id, (u.first_name||' '||u.last_name) AS assigned_to, "
                "t.title, t.due_date, t.priority, t.status, "
                "CASE WHEN t.due_date < date('now') AND t.status NOT IN ('DONE','CANCELLED') "
                "THEN 'OVERDUE' ELSE '' END AS flag "
                "FROM tasks t JOIN users u ON t.assigned_to=u.user_id "
                "WHERE t.status IN ('OPEN','IN_PROGRESS') ORDER BY t.due_date ASC LIMIT 100"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 5) {
            UI::header("UPDATE TASK");
            int id = UI::inputInt("Task ID");
            std::string status   = UI::input("New Status [OPEN/IN_PROGRESS/DONE/DEFERRED/CANCELLED]", false);
            std::string priority = UI::input("New Priority [LOW/NORMAL/HIGH/URGENT]", false);

            std::string sql = "UPDATE tasks SET task_id=task_id";
            std::vector<std::string> params;
            if (!status.empty())   { sql += ",status=?";   params.push_back(status);   }
            if (!priority.empty()) { sql += ",priority=?"; params.push_back(priority); }
            sql += " WHERE task_id=?";
            params.push_back(std::to_string(id));
            db_run(sql, params);
            UI::ok("Task updated.");
            UI::pause();
        }
    }
}

// ============================================================
//  ANALYTICS MODULE
// ============================================================

void analytics_menu() {
    while (true) {
        UI::header("ANALYTICS & REPORTS", C::MG);
        UI::mitem(1,  "Sales Performance by Rep",  "win rate, revenue");
        UI::mitem(2,  "Lead Conversion Funnel",     "status breakdown");
        UI::mitem(3,  "Quota Attainment Report",    "target vs achieved");
        UI::mitem(4,  "Top Deals by Value",         "largest active deals");
        UI::mitem(5,  "Campaign ROI",               "budget vs leads");
        UI::mitem(6,  "Company Leaderboard",        "by deal value");
        UI::mitem(7,  "Lead Score Buckets",         "A/B/C/D analysis");
        UI::mitem(8,  "Win/Loss Analysis",          "stage where deals die");
        UI::mitem(9,  "Monthly Revenue Trend",      "ASCII bar chart");
        UI::mitem(0,  "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 9);
        if (ch == 0) return;

        if (ch == 1) {
            UI::header("SALES PERFORMANCE BY REP");
            auto rows = db_query(
                "SELECT (u.first_name||' '||u.last_name) AS rep, u.territory, "
                "COUNT(DISTINCT l.lead_id) AS leads, "
                "COUNT(DISTINCT d.deal_id) AS deals, "
                "CAST(COALESCE(SUM(CASE WHEN ps.is_closed_won=1 THEN d.amount ELSE 0 END),0) AS TEXT) AS revenue_won, "
                "CAST(ROUND(100.0*COUNT(DISTINCT CASE WHEN ps.is_closed_won=1 THEN d.deal_id END)/MAX(1,COUNT(DISTINCT d.deal_id)),1) AS TEXT) AS win_rate, "
                "COUNT(DISTINCT a.activity_id) AS activities "
                "FROM users u "
                "LEFT JOIN leads l ON l.owner_id=u.user_id "
                "LEFT JOIN deals d ON d.owner_id=u.user_id "
                "LEFT JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "LEFT JOIN activities a ON a.owner_id=u.user_id "
                "WHERE u.role_id>=3 GROUP BY u.user_id ORDER BY revenue_won DESC"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("LEAD CONVERSION FUNNEL");
            auto rows = db_query(
                "SELECT status, COUNT(*) AS count, "
                "CAST(ROUND(100.0*COUNT(*)/(SELECT COUNT(*) FROM leads),1) AS TEXT) AS pct "
                "FROM leads GROUP BY status ORDER BY count DESC"
            );
            if (rows.size() > 1) {
                auto cm = col_map(rows[0]);
                std::cout << "\n";
                for (int i=1;i<(int)rows.size();++i) {
                    int cnt = std::stoi(rows[i][cm["count"]]);
                    std::cout << "  " << C::YL << std::setw(14) << std::left << rows[i][cm["status"]]
                              << C::GN << std::string(cnt*2,'#') << C::R
                              << " " << cnt << " (" << rows[i][cm["pct"]] << "%)\n";
                }
            }
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("QUOTA ATTAINMENT REPORT");
            auto rows = db_query(
                "SELECT (u.first_name||' '||u.last_name) AS rep, "
                "st.year, st.month, st.target_amt, st.achieved, "
                "CAST(ROUND(100.0*st.achieved/MAX(1,st.target_amt),1) AS TEXT) AS attainment_pct "
                "FROM sales_targets st JOIN users u ON st.user_id=u.user_id "
                "ORDER BY st.year DESC, st.month DESC, attainment_pct DESC"
            );
            if (rows.size() > 1) {
                auto cm = col_map(rows[0]);
                for (int i=1;i<(int)rows.size();++i) {
                    double pct = std::stod(rows[i][cm["attainment_pct"]]);
                    const char* clr = pct>=100 ? C::GN : (pct>=70 ? C::YL : C::RD);
                    std::cout << "  " << C::WH << std::setw(22) << std::left << rows[i][cm["rep"]]
                              << clr << rows[i][cm["attainment_pct"]] << "% "
                              << C::GY << "Target:Rs." << rows[i][cm["target_amt"]]
                              << " Got:Rs." << rows[i][cm["achieved"]] << C::R << "\n";
                }
            }
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("TOP 20 ACTIVE DEALS");
            auto rows = db_query(
                "SELECT d.deal_id, d.deal_name, ps.stage_name, "
                "CAST(d.amount AS TEXT) AS amount, "
                "CAST(ROUND(d.amount*d.probability/100.0,0) AS TEXT) AS weighted, "
                "d.expected_close, co.company_name "
                "FROM deals d JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "LEFT JOIN companies co ON d.company_id=co.company_id "
                "WHERE d.is_active=1 ORDER BY d.amount DESC LIMIT 20"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 5) {
            UI::header("CAMPAIGN ROI");
            auto rows = db_query(
                "SELECT campaign_name, type, status, budget, spent, "
                "target_leads, actual_leads, "
                "CAST(ROUND(CAST(spent AS REAL)/MAX(1,actual_leads),0) AS TEXT) AS cost_per_lead, "
                "CAST(ROUND(100.0*actual_leads/MAX(1,target_leads),1) AS TEXT) AS achievement_pct "
                "FROM campaigns ORDER BY actual_leads DESC"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 6) {
            UI::header("COMPANY LEADERBOARD");
            auto rows = db_query(
                "SELECT co.company_name, COUNT(d.deal_id) AS deals, "
                "CAST(COALESCE(SUM(d.amount),0) AS TEXT) AS total_value, "
                "i.industry_name "
                "FROM companies co "
                "LEFT JOIN deals d ON d.company_id=co.company_id AND d.is_active=1 "
                "LEFT JOIN industries i ON co.industry_id=i.industry_id "
                "GROUP BY co.company_id ORDER BY total_value DESC LIMIT 20"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 7) {
            UI::header("LEAD SCORE BUCKET ANALYSIS");
            auto rows = db_query(
                "SELECT "
                "CASE WHEN lead_score>=80 THEN 'A (80-100)' "
                "     WHEN lead_score>=60 THEN 'B (60-79)' "
                "     WHEN lead_score>=40 THEN 'C (40-59)' "
                "     ELSE 'D (0-39)' END AS bucket, "
                "COUNT(*) AS leads, "
                "SUM(is_converted) AS converted, "
                "CAST(ROUND(100.0*SUM(is_converted)/MAX(1,COUNT(*)),1) AS TEXT) AS conv_rate, "
                "CAST(ROUND(AVG(budget),0) AS TEXT) AS avg_budget "
                "FROM leads GROUP BY bucket ORDER BY bucket"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 8) {
            UI::header("WIN/LOSS ANALYSIS");
            auto rows = db_query(
                "SELECT lost_reason, COUNT(*) AS count FROM deals "
                "WHERE lost_reason IS NOT NULL AND lost_reason!='' "
                "GROUP BY lost_reason ORDER BY count DESC"
            );
            std::cout << "\n  Lost Reasons:\n";
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 9) {
            UI::header("MONTHLY REVENUE TREND");
            auto rows = db_query(
                "SELECT strftime('%Y-%m',d.actual_close) AS month, "
                "COUNT(*) AS deals, COALESCE(SUM(d.amount),0) AS revenue "
                "FROM deals d JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "WHERE ps.is_closed_won=1 AND d.actual_close IS NOT NULL "
                "GROUP BY month ORDER BY month DESC LIMIT 12"
            );
            if (rows.size() > 1) {
                auto cm = col_map(rows[0]);
                double maxR = 0;
                for (int i=1;i<(int)rows.size();++i)
                    maxR = std::max(maxR, std::stod(rows[i][cm["revenue"]]));
                std::cout << "\n";
                for (int i=1;i<(int)rows.size();++i) {
                    double rev = std::stod(rows[i][cm["revenue"]]);
                    int bar = maxR>0 ? (int)(40.0*rev/maxR) : 0;
                    std::cout << "  " << C::CY << rows[i][cm["month"]] << C::R << " "
                              << C::GN << std::string(bar,'#') << C::GY << std::string(40-bar,'-')
                              << C::R << " Rs." << C::WH << (long long)rev << C::R << "\n";
                }
            }
            UI::pause();
        }
    }
}

// ============================================================
//  COMPANY MODULE
// ============================================================

void companies_menu() {
    while (true) {
        UI::header("COMPANY / ACCOUNTS", C::CY);
        UI::mitem(1, "View All Companies",  "sorted by revenue");
        UI::mitem(2, "Add Company",         "new account");
        UI::mitem(3, "Company 360 View",    "contacts + deals");
        UI::mitem(4, "Search Companies",    "by name");
        UI::mitem(0, "Back");
        UI::line();

        int ch = UI::inputInt("Select", 0, 4);
        if (ch == 0) return;

        if (ch == 1) {
            UI::header("ALL COMPANIES");
            auto rows = db_query(
                "SELECT co.company_id, co.company_name, i.industry_name, "
                "CAST(co.annual_revenue AS TEXT) AS revenue, "
                "co.employee_count, co.rating, co.city "
                "FROM companies co "
                "LEFT JOIN industries i ON co.industry_id=i.industry_id "
                "ORDER BY co.annual_revenue DESC LIMIT 100"
            );
            UI::table(rows);
            UI::pause();
        }

        else if (ch == 2) {
            UI::header("ADD COMPANY", C::GN);
            std::string name = UI::input("Company Name");
            std::string web  = UI::input("Website", false);
            auto inds = db_query("SELECT industry_id, industry_name FROM industries ORDER BY industry_name");
            for (int i=1;i<(int)inds.size();++i)
                std::cout << "  " << C::YL << inds[i][0] << C::R << ". " << inds[i][1] << "\n";
            int indId = UI::inputInt("Industry ID");
            double rev = UI::inputDouble("Annual Revenue (Rs.)");
            int emp    = UI::inputInt("Employee Count", 1, 999999);
            std::cout << "  Rating: HOT / WARM / COLD / UNKNOWN\n";
            std::string rating = UI::input("Rating");
            std::string city   = UI::input("City", false);

            db_run(
                "INSERT INTO companies(industry_id,owner_id,company_name,website,annual_revenue,employee_count,rating,city) "
                "VALUES(?,?,?,?,?,?,?,?)",
                {std::to_string(indId), std::to_string(g_session.user_id),
                 name, web, std::to_string(rev), std::to_string(emp), rating, city}
            );
            UI::ok("Company added! ID: " + std::to_string(db_last_id()));
            UI::pause();
        }

        else if (ch == 3) {
            UI::header("COMPANY 360 VIEW");
            int id = UI::inputInt("Company ID");
            auto rows = db_query(
                "SELECT co.company_id, co.company_name, i.industry_name, "
                "CAST(co.annual_revenue AS TEXT) AS revenue, co.employee_count, "
                "co.rating, co.website, co.city "
                "FROM companies co LEFT JOIN industries i ON co.industry_id=i.industry_id "
                "WHERE co.company_id=?",
                {std::to_string(id)}
            );
            if (rows.size() < 2) { UI::err("Not found."); UI::pause(); continue; }
            auto cm = col_map(rows[0]);
            auto& r = rows[1];
            UI::line();
            UI::info("Company",    r[cm["company_name"]], C::CY);
            UI::info("Industry",   r[cm["industry_name"]]);
            UI::info("Revenue",    "Rs."+r[cm["revenue"]], C::GN);
            UI::info("Employees",  r[cm["employee_count"]]);
            UI::info("Rating",     r[cm["rating"]], C::YL);
            UI::info("Website",    r[cm["website"]]);
            UI::info("City",       r[cm["city"]]);
            UI::line();

            auto contacts = db_query(
                "SELECT contact_id, (first_name||' '||COALESCE(last_name,'')) AS name, "
                "job_title, email, lead_score FROM contacts WHERE company_id=?",
                {std::to_string(id)}
            );
            std::cout << "\n  " << C::B << "Contacts:\n" << C::R;
            UI::table(contacts);

            auto deals = db_query(
                "SELECT d.deal_id, d.deal_name, ps.stage_name, CAST(d.amount AS TEXT) AS amount "
                "FROM deals d JOIN pipeline_stages ps ON d.stage_id=ps.stage_id "
                "WHERE d.company_id=?",
                {std::to_string(id)}
            );
            std::cout << "\n  " << C::B << "Deals:\n" << C::R;
            UI::table(deals);
            UI::pause();
        }

        else if (ch == 4) {
            UI::header("SEARCH COMPANIES");
            std::string kw = UI::input("Keyword");
            auto rows = db_query(
                "SELECT company_id, company_name, annual_revenue, rating, city "
                "FROM companies WHERE company_name LIKE ? LIMIT 30",
                {"%"+kw+"%"}
            );
            UI::table(rows);
            UI::pause();
        }
    }
}

// ============================================================
//  MAIN
// ============================================================

int main() {
    db_open("crm.db");
    setup_schema();

    if (!do_login()) {
        sqlite3_close(DB);
        return 0;
    }

    while (g_session.logged_in) {
        UI::header("CRM SALES PIPELINE SYSTEM  --  " + g_session.full_name, C::CY);
        std::cout << C::GY << "  " << UI::timestamp()
                  << "  |  Territory: " << C::CY << g_session.territory << C::R << "\n\n";

        UI::mitem(1, "Dashboard",   "KPIs, pipeline, tasks");
        UI::mitem(2, "Leads",       "manage and convert leads");
        UI::mitem(3, "Deals",       "pipeline and forecasting");
        UI::mitem(4, "Contacts",    "customer profiles");
        UI::mitem(5, "Companies",   "account management");
        UI::mitem(6, "Activities",  "calls, emails, meetings");
        UI::mitem(7, "Tasks",       "to-dos and follow-ups");
        UI::mitem(8, "Analytics",   "reports and insights");
        UI::mitem(9, "Logout");
        UI::mitem(0, "Exit");
        UI::line();

        int ch = UI::inputInt("Select", 0, 9);
        switch (ch) {
            case 1: show_dashboard();   break;
            case 2: leads_menu();       break;
            case 3: deals_menu();       break;
            case 4: contacts_menu();    break;
            case 5: companies_menu();   break;
            case 6: activities_menu();  break;
            case 7: tasks_menu();       break;
            case 8: analytics_menu();   break;
            case 9:
                db_run("INSERT INTO audit_log(user_id,action,table_name) VALUES(?,?,?)",
                       {std::to_string(g_session.user_id), "LOGOUT", "users"});
                g_session = Session{};
                UI::ok("Logged out.");
                if (!do_login()) { sqlite3_close(DB); return 0; }
                break;
            case 0:
                if (UI::confirm("Exit CRM?")) {
                    sqlite3_close(DB);
                    std::cout << "\n  Goodbye!\n\n";
                    return 0;
                }
                break;
        }
    }
    sqlite3_close(DB);
    return 0;
}