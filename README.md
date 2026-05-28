# Mini CRM - Sales Pipeline System

<p align="center">
  <b>SQLite3 + C++17 + Terminal UI</b><br>
  Lightweight CRM system with lead management, deal tracking, analytics, and reporting.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-blue.svg" />
  <img src="https://img.shields.io/badge/Database-SQLite3-green.svg" />
  <img src="https://img.shields.io/badge/Platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg" />
</p>

---

# Overview

Mini CRM is a lightweight **Sales Pipeline & Customer Relationship Management (CRM)** system developed using **C++17** and **SQLite3**.

The project is completely self-contained in a **single `main.cpp` file** and does not require:

* MySQL server
* External ORM libraries
* Connector frameworks
* CMake configuration

The application automatically creates the SQLite database and inserts demo seed data on first launch.

---

# Features

## Dashboard

* KPI cards
* Pipeline funnel visualization
* Open tasks summary

## Lead Management

* Add and qualify leads
* Lead scoring
* Convert leads into deals using transactions

## Deal Management

* Pipeline stage tracking
* Close deals as won/lost
* Revenue reporting

## Contacts & Companies

* Contact profile management
* Company 360° view
* Search functionality
* Activity history

## Activities & Tasks

* Log calls, meetings, and emails
* Team activity feed
* Task assignment and overdue tracking

## Analytics & Reports

* Sales performance reports
* Funnel analytics
* Campaign reports
* Win/Loss analysis
* Monthly revenue ASCII charts
* Team leaderboard

---

# Tech Stack

| Technology  | Usage             |
| ----------- | ----------------- |
| C++17       | Core application  |
| SQLite3     | Embedded database |
| g++         | Compilation       |
| Terminal UI | Console interface |

---

# Project Structure

```bash
Mini-CRM/
│── main.cpp
│── README.md
│── .gitignore
│── LICENSE
```

---

# Prerequisites

## Ubuntu / Debian

```bash
sudo apt update
sudo apt install g++ libsqlite3-dev
```

---

## macOS (Homebrew)

```bash
brew install sqlite3
```

SQLite3 is usually pre-installed on macOS.

---

## Windows (MSYS2 / MinGW)

```bash
pacman -S mingw-w64-x86_64-gcc
pacman -S mingw-w64-x86_64-sqlite3
```

---

# Running the Project

## Option 1 — GitHub Codespaces

### Step 1: Open Codespaces

1. Open the GitHub repository
2. Click the green **Code** button
3. Open the **Codespaces** tab
4. Click **Create codespace on main**

---

### Step 2: Install SQLite3

Open the terminal and run:

```bash
sudo apt update
sudo apt install -y g++ libsqlite3-dev
```

---

### Step 3: Compile

```bash
g++ -std=c++17 -O2 -o crm main.cpp -lsqlite3
```

---

### Step 4: Run

```bash
./crm
```

---

# Option 2 — Local Machine

## Step 1: Clone Repository

```bash
git clone https://github.com/YOUR_USERNAME/mini-crm.git
```

---

## Step 2: Open Project Folder

```bash
cd mini-crm
```

---

## Step 3: Compile

### Linux / macOS

```bash
g++ -std=c++17 -O2 -o crm main.cpp -lsqlite3
```

### Windows

```bash
g++ -std=c++17 -O2 -o crm.exe main.cpp -lsqlite3
```

---

## Step 4: Run

### Linux / macOS

```bash
./crm
```

### Windows

```bash
crm.exe
```

---

# Database

The SQLite database file:

```bash
crm.db
```

is automatically generated on first run.

The application also inserts demo seed data automatically.

---

# Login Credentials

| Username | Password   | Role          | Territory   |
| -------- | ---------- | ------------- | ----------- |
| admin    | Admin@1234 | SUPER_ADMIN   | All India   |
| rahul.m  | Admin@1234 | SALES_MANAGER | North India |
| priya.s  | Admin@1234 | SALES_MANAGER | West India  |
| amit.k   | Admin@1234 | SALES_REP     | Delhi NCR   |
| sneha.r  | Admin@1234 | SALES_REP     | South India |
| vikram.p | Admin@1234 | SALES_REP     | UP & Bihar  |
| rohit.b  | Admin@1234 | SALES_REP     | Haryana     |

> These credentials are for demo/testing purposes only.

---

# Database Schema

## Tables

* roles
* departments
* users
* industries
* companies
* contacts
* lead_sources
* leads
* pipelines
* pipeline_stages
* deals
* deal_stage_history
* products
* deal_products
* activity_types
* activities
* tasks
* campaigns
* sales_targets
* audit_log

---

# Seed Data

The application automatically inserts:

* 7 users
* 15 companies
* 15 contacts
* 12 leads
* 2 pipelines
* 11 deals
* 10 activities
* 9 tasks
* 4 campaigns
* 12 products

---

# Reset Database

To recreate the database from scratch:

## Linux / macOS

```bash
rm crm.db
./crm
```

## Windows

```bash
del crm.db
crm.exe
```

---

# Future Improvements

* Password hashing using bcrypt
* REST API support
* CSV export
* GUI version
* Email notifications
* Multi-file modular architecture

---

# License

This project is licensed under the MIT License.

---

# Author

**Taniya**
