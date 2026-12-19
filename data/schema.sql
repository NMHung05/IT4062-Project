PRAGMA journal_mode = WAL;
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS users (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  username    TEXT NOT NULL UNIQUE CHECK (length(username) BETWEEN 4 AND 20),
  pass_hash   TEXT NOT NULL,  -- SHA-256 dạng hex
  fullname    TEXT NOT NULL,
  role        TEXT NOT NULL DEFAULT 'USER'   CHECK (role IN ('USER','ADMIN')),
  status      TEXT NOT NULL DEFAULT 'ACTIVE' CHECK (status IN ('ACTIVE','LOCKED')),
  created_at  TEXT NOT NULL DEFAULT (datetime('now','localtime'))
);

CREATE TABLE IF NOT EXISTS zones (
  id          TEXT PRIMARY KEY,
  description TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS seats (
  id      TEXT PRIMARY KEY,
  zone    TEXT NOT NULL REFERENCES zones(id),
  status  TEXT NOT NULL DEFAULT 'ACTIVE' CHECK (status IN ('ACTIVE','LOCKED')),
  note    TEXT
);

CREATE TABLE IF NOT EXISTS bookings (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id     INTEGER NOT NULL REFERENCES users(id),
  seat_id     TEXT    NOT NULL REFERENCES seats(id),
  date        TEXT    NOT NULL,  -- YYYY-MM-DD
  start_hour  INTEGER NOT NULL CHECK (start_hour BETWEEN 7 AND 20),
  end_hour    INTEGER NOT NULL CHECK (end_hour > start_hour AND end_hour <= 21
                                      AND end_hour - start_hour <= 4),
  status      TEXT NOT NULL DEFAULT 'BOOKED'
              CHECK (status IN ('BOOKED','CANCELLED','DONE')),
  created_at  TEXT NOT NULL DEFAULT (datetime('now','localtime')),
  updated_at  TEXT
);
CREATE INDEX IF NOT EXISTS idx_bookings_user ON bookings(user_id, date);
CREATE INDEX IF NOT EXISTS idx_bookings_date ON bookings(date, status);

-- Mỗi giờ của một lượt đặt là một dòng; khóa chính chặn đặt trùng.
CREATE TABLE IF NOT EXISTS booking_slots (
  booking_id  INTEGER NOT NULL REFERENCES bookings(id) ON DELETE CASCADE,
  seat_id     TEXT    NOT NULL,
  date        TEXT    NOT NULL,
  hour        INTEGER NOT NULL,
  PRIMARY KEY (seat_id, date, hour)
);
