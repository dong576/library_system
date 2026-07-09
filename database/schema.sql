-- 创建数据库
CREATE DATABASE IF NOT EXISTS library_db;
USE library_db;

-- 1. 用户表
DROP TABLE IF EXISTS users;
CREATE TABLE users (
    id INT PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) UNIQUE NOT NULL,
    password VARCHAR(255) NOT NULL,
    role ENUM('admin', 'user') DEFAULT 'user',
    real_name VARCHAR(50) NOT NULL,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP
);

-- 2. 图书表
DROP TABLE IF EXISTS books;
CREATE TABLE books (
    id INT PRIMARY KEY AUTO_INCREMENT,
    isbn VARCHAR(20) UNIQUE,
    title VARCHAR(200) NOT NULL,
    author VARCHAR(100),
    total_stock INT DEFAULT 1,
    available_stock INT DEFAULT 1
);

-- 3. 借阅记录表（已修复 ENUM 和 DATE_ADD 问题）
DROP TABLE IF EXISTS borrow_records;
CREATE TABLE borrow_records (
    id INT PRIMARY KEY AUTO_INCREMENT,
    book_id INT,
    user_id INT,
    borrow_date DATETIME DEFAULT CURRENT_TIMESTAMP,
    due_date DATETIME DEFAULT (CURRENT_DATE + INTERVAL 30 DAY),
    return_date DATETIME NULL,
    status VARCHAR(20) DEFAULT '借出',
    FOREIGN KEY (book_id) REFERENCES books(id),
    FOREIGN KEY (user_id) REFERENCES users(id)
);

-- 插入测试用户
INSERT INTO users (username, password, role, real_name) VALUES 
('admin', 'admin123', 'admin', '系统管理员'),
('zhangsan', '123456', 'user', '张三'),
('lisi', '123456', 'user', '李四');

-- 插入测试图书
INSERT INTO books (isbn, title, author, total_stock, available_stock) VALUES 
('978-7-111-12345-6', 'C++ Primer', 'Lippman', 3, 3),
('978-7-111-67890-1', 'Python核心编程', 'Wesley', 1, 1),
('978-7-302-45678-9', '深入理解计算机系统', 'Randal E. Bryant', 2, 2);