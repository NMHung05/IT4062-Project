-- Mật khẩu admin mặc định: admin123
INSERT OR IGNORE INTO users (username, pass_hash, fullname, role) VALUES
  ('admin', '240be518fabd2724ddb6f04eeb1da5967448d7e831c08c8fa822809f74c720a9', 'Quản trị viên', 'ADMIN');

INSERT OR IGNORE INTO zones (id, description) VALUES
  ('A', 'Khu yên tĩnh'),
  ('B', 'Khu học nhóm'),
  ('C', 'Khu máy tính');

INSERT OR IGNORE INTO seats (id, zone) VALUES
  ('A01','A'), ('A02','A'), ('A03','A'), ('A04','A'), ('A05','A'),
  ('A06','A'), ('A07','A'), ('A08','A'), ('A09','A'), ('A10','A'),
  ('A11','A'), ('A12','A'), ('A13','A'), ('A14','A'), ('A15','A'),
  ('A16','A'), ('A17','A'), ('A18','A'), ('A19','A'), ('A20','A'),
  ('B01','B'), ('B02','B'), ('B03','B'), ('B04','B'), ('B05','B'),
  ('B06','B'), ('B07','B'), ('B08','B'), ('B09','B'), ('B10','B'),
  ('B11','B'), ('B12','B'), ('B13','B'), ('B14','B'), ('B15','B'),
  ('B16','B'), ('B17','B'), ('B18','B'), ('B19','B'), ('B20','B'),
  ('C01','C'), ('C02','C'), ('C03','C'), ('C04','C'), ('C05','C'),
  ('C06','C'), ('C07','C'), ('C08','C'), ('C09','C'), ('C10','C');
