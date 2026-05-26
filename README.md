# Mini CRM - Sales Pipeline System
SQLite3 + C++17 | Single file | No MySQL, no connector libraries

---

## Prerequisites

### Ubuntu / Debian
    sudo apt update
    sudo apt install g++ libsqlite3-dev

### macOS (Homebrew)
    brew install sqlite3
    # SQLite3 is also pre-installed on macOS, usually just works.

### Windows (MSYS2 / MinGW)
    pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-sqlite3

---

## Compile

    g++ -std=c++17 -O2 -o crm main.cpp -lsqlite3

That is the only command needed. No CMake, no MySQL server, no connector.

---

## Run

    ./crm

On Windows:

    crm.exe

The database file `crm.db` is created automatically in the current directory
on first run. All seed data (companies, leads, deals, contacts, etc.) is
inserted automatically.

---

## Login Credentials

| Username  | Password   | Role           | Territory     |
|-----------|------------|----------------|---------------|
| admin     | Admin@1234 | SUPER_ADMIN    | All India     |
| rahul.m   | Admin@1234 | SALES_MANAGER  | North India   |
| priya.s   | Admin@1234 | SALES_MANAGER  | West India    |
| amit.k    | Admin@1234 | SALES_REP      | Delhi NCR     |
| sneha.r   | Admin@1234 | SALES_REP      | South India   |
| vikram.p  | Admin@1234 | SALES_REP      | UP & Bihar    |
| rohit.b   | Admin@1234 | SALES_REP      | Haryana       |

---

## Features

- Dashboard        — KPI cards, pipeline funnel bar chart, open tasks
- Lead Management  — add, qualify, score, convert to deal (with transaction)
- Deal Management  — pipeline view, stage movement, close won/lost, revenue report
- Contacts         — profiles, search, activity history
- Companies        — 360 view with contacts + deals
- Activities       — log calls/emails/meetings, team feed, sentiment analytics
- Tasks            — create, assign, complete, overdue detection
- Analytics        — 9 reports: performance, funnel, quota, campaigns, leaderboard,
                     score buckets, win/loss, monthly revenue ASCII bar chart

## Database

`crm.db` (SQLite3, auto-created on first run)

Tables: roles, departments, users, industries, companies, contacts,
        lead_sources, leads, pipelines, pipeline_stages, deals,
        deal_stage_history, products, deal_products, activity_types,
        activities, tasks, campaigns, sales_targets, audit_log

Seed data: 7 users, 15 companies, 15 contacts, 12 leads,
           2 pipelines, 11 deals, 10 activities, 9 tasks,
           4 campaigns, 12 products

## Reset database

Just delete crm.db and run again:

    rm crm.db
    ./crm