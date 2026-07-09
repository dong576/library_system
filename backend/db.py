# backend/db.py

import os
import sys
import logging
from dotenv import load_dotenv

# ------------------------------------------------------------
# 1. 定位项目根目录（不打印）
# ------------------------------------------------------------
def get_project_root():
    if getattr(sys, 'frozen', False):
        return os.path.dirname(sys.executable)
    else:
        return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PROJECT_ROOT = get_project_root()

# ------------------------------------------------------------
# 2. 加载 .env（明确指定全路径）
# ------------------------------------------------------------
dotenv_path = os.path.join(PROJECT_ROOT, '.env')
load_dotenv(dotenv_path)

# ------------------------------------------------------------
# 3. 配置日志（写入项目根目录）
# ------------------------------------------------------------
log_path = os.path.join(PROJECT_ROOT, 'app.log')
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(levelname)s - %(message)s',
    filename=log_path,
    filemode='a'
)

# 以下保留您原有的所有数据库函数（get_connection、handle_login等）
# ...

import pymysql
import json

DB_CONFIG = {
    'host': 'localhost',
    'user': 'root',
    'password': 'admin123',  # 记得改
    'database': 'library_db',
    'charset': 'utf8mb4'
}

def get_connection():
    return pymysql.connect(
        host=os.getenv('DB_HOST', 'localhost'),
        port=int(os.getenv('DB_PORT', 3306)),
        user=os.getenv('DB_USER', 'root'),
        password=os.getenv('DB_PASSWORD', ''),
        database=os.getenv('DB_NAME', 'library_db'),
        charset='utf8mb4',
        autocommit=False
    )

def handle_login(username, password):
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 注意：这里查询增加 status 字段
            sql = "SELECT id, username, role, real_name, status FROM users WHERE username=%s AND password=%s"
            cursor.execute(sql, (username, password))
            row = cursor.fetchone()
            if not row:
                return {'status': 'error', 'message': '用户名或密码错误'}
            if row[4] == 'disabled':
                return {'status': 'error', 'message': '账号已被禁用，请联系管理员'}
            return {
                'status': 'success',
                'data': {
                    'id': row[0],
                    'username': row[1],
                    'role': row[2],
                    'real_name': row[3]
                }
            }
    finally:
        conn.close()

def search_books(keyword):
    """
    支持更灵活的搜索语法：
    - 无前缀词：OR 关系（任意一个匹配即可）
    - +前缀词：AND 关系（必须全部匹配）
    - -前缀词：排除（必须不匹配）
    示例：
        "C++ Primer" → 标题包含 C++ 或 Primer
        "+C++ Primer" → 必须包含 C++，且 (包含 Primer 或空)
        "+C++ +Primer" → 必须同时包含 C++ 和 Primer
        "C++ -入门" → 包含 C++ 且不包含入门
    """
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            plus_terms = []
            minus_terms = []
            normal_terms = []
            if keyword.strip():
                for term in keyword.strip().split():
                    if term.startswith('+'):
                        plus_terms.append(term[1:])
                    elif term.startswith('-'):
                        minus_terms.append(term[1:])
                    else:
                        normal_terms.append(term)

            sql = "SELECT id, isbn, title, author, total_stock, available_stock FROM books WHERE 1=1"
            params = []

            # 处理排除词（NOT LIKE）
            for term in minus_terms:
                sql += " AND title NOT LIKE %s"
                params.append(f'%{term}%')

            # 处理强制词（AND）
            for term in plus_terms:
                sql += " AND title LIKE %s"
                params.append(f'%{term}%')

            # 处理普通词（OR）
            if normal_terms:
                or_conditions = []
                for term in normal_terms:
                    or_conditions.append("title LIKE %s")
                    params.append(f'%{term}%')
                sql += f" AND ({' OR '.join(or_conditions)})"

            cursor.execute(sql, params)
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'id': row[0],
                    'isbn': row[1],
                    'title': row[2],
                    'author': row[3],
                    'total_stock': row[4],
                    'available_stock': row[5]
                })
            return {'status': 'success', 'data': result}
    finally:
        conn.close()


def get_borrowers_by_book(title_keyword, include_history=False):
    """
    查询某本书的借阅记录
    :param include_history: True 查询全部，False 只查正在借出的
    """
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 基础 SQL
            sql = """
                  SELECT u.username, \
                         u.real_name, \
                         br.borrow_date, \
                         br.due_date, \
                         br.return_date, \
                         br.status, \
                         b.title
                  FROM borrow_records br
                           JOIN books b ON br.book_id = b.id
                           JOIN users u ON br.user_id = u.id
                  WHERE b.title LIKE %s \
                  """
            # 核心优化：如果不需要历史，只查“借出”状态
            if not include_history:
                sql += " AND br.status = '借出'"

            sql += " ORDER BY br.borrow_date DESC"

            cursor.execute(sql, (f'%{title_keyword}%',))
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'username': row[0],
                    'real_name': row[1],
                    'borrow_date': row[2].strftime('%Y-%m-%d %H:%M:%S') if row[2] else None,
                    'due_date': row[3].strftime('%Y-%m-%d %H:%M:%S') if row[3] else None,
                    'return_date': row[4].strftime('%Y-%m-%d %H:%M:%S') if row[4] else None,
                    'status': row[5],
                    'title': row[6]
                })
            return {'status': 'success', 'data': result}
    finally:
        conn.close()

def borrow_book(book_id, user_id):
    """
    借书（带悲观锁）
    1. 开启事务
    2. SELECT ... FOR UPDATE 锁定图书行
    3. 检查 available_stock > 0
    4. 插入借阅记录
    5. 扣减库存
    6. 提交事务
    """
    logging.info(f"用户 {user_id} 尝试借阅图书 {book_id}")
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 1. 开启事务
            conn.begin()

            # 2. 锁定图书行（悲观锁）
            sql = "SELECT id, title, available_stock FROM books WHERE id = %s FOR UPDATE"
            cursor.execute(sql, (book_id,))
            book = cursor.fetchone()
            if not book:
                conn.rollback()
                return {'status': 'error', 'message': '图书不存在'}

            if book[2] <= 0:
                conn.rollback()
                return {'status': 'error', 'message': '库存不足，无法借阅'}

            # 3. 插入借阅记录
            insert_sql = """
                INSERT INTO borrow_records (book_id, user_id, borrow_date, due_date, status)
                VALUES (%s, %s, NOW(), DATE_ADD(NOW(), INTERVAL 30 DAY), '借出')
            """
            cursor.execute(insert_sql, (book_id, user_id))

            # 4. 扣减库存
            update_sql = "UPDATE books SET available_stock = available_stock - 1 WHERE id = %s"
            cursor.execute(update_sql, (book_id,))

            # 5. 提交事务
            conn.commit()
            return {
                'status': 'success',
                'message': f'成功借阅《{book[1]}》',
                'data': {'book_title': book[1]}
            }
    except Exception as e:
        conn.rollback()
        return {'status': 'error', 'message': f'借书失败: {str(e)}'}
    finally:
        conn.close()

def return_book(borrow_record_id):
    """还书：更新状态 + 增加库存"""
    logging.info(f"用户归还借阅记录 {record_id}")
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            conn.begin()

            # 检查借阅记录是否存在且为'借出'状态
            check_sql = "SELECT book_id FROM borrow_records WHERE id = %s AND status = '借出'"
            cursor.execute(check_sql, (borrow_record_id,))
            result = cursor.fetchone()
            if not result:
                conn.rollback()
                return {'status': 'error', 'message': '借阅记录不存在或已归还'}

            book_id = result[0]

            # 更新借阅记录
            update_sql = "UPDATE borrow_records SET status = '已归还', return_date = NOW() WHERE id = %s"
            cursor.execute(update_sql, (borrow_record_id,))

            # 增加库存
            stock_sql = "UPDATE books SET available_stock = available_stock + 1 WHERE id = %s"
            cursor.execute(stock_sql, (book_id,))

            conn.commit()
            return {'status': 'success', 'message': '还书成功'}
    except Exception as e:
        conn.rollback()
        return {'status': 'error', 'message': f'还书失败: {str(e)}'}
    finally:
        conn.close()

def get_my_borrows(user_id):
    """查询某个用户的所有借阅记录（含已还）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            sql = """
                SELECT 
                    br.id,
                    b.title,
                    br.borrow_date,
                    br.due_date,
                    br.status,
                    br.return_date
                FROM borrow_records br
                JOIN books b ON br.book_id = b.id
                WHERE br.user_id = %s
                ORDER BY br.borrow_date DESC
            """
            cursor.execute(sql, (user_id,))
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'record_id': row[0],
                    'title': row[1],
                    'borrow_date': row[2].strftime('%Y-%m-%d %H:%M:%S') if row[2] else None,
                    'due_date': row[3].strftime('%Y-%m-%d %H:%M:%S') if row[3] else None,
                    'status': row[4],
                    'return_date': row[5].strftime('%Y-%m-%d %H:%M:%S') if row[5] else None
                })
            return {'status': 'success', 'data': result}
    finally:
        conn.close()


def add_book(isbn, title, author, total_stock):
    """管理员添加图书"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 检查 ISBN 是否已存在
            cursor.execute("SELECT id FROM books WHERE isbn = %s", (isbn,))
            if cursor.fetchone():
                return {'status': 'error', 'message': f'ISBN {isbn} 已存在'}

            sql = "INSERT INTO books (isbn, title, author, total_stock, available_stock) VALUES (%s, %s, %s, %s, %s)"
            cursor.execute(sql, (isbn, title, author, total_stock, total_stock))
            conn.commit()
            return {'status': 'success', 'message': f'图书《{title}》添加成功', 'data': {'id': cursor.lastrowid}}
    finally:
        conn.close()


def delete_book(book_id):
    """管理员删除图书（检查是否被借出）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 检查是否有未归还的借阅记录
            cursor.execute("SELECT id FROM borrow_records WHERE book_id = %s AND status = '借出'", (book_id,))
            if cursor.fetchone():
                return {'status': 'error', 'message': '该书尚有借出记录，无法删除'}

            cursor.execute("DELETE FROM books WHERE id = %s", (book_id,))
            if cursor.rowcount == 0:
                return {'status': 'error', 'message': '图书不存在'}
            conn.commit()
            return {'status': 'success', 'message': '图书删除成功'}
    finally:
        conn.close()


def update_book_stock(book_id, new_total_stock):
    """管理员修改库存（新购增加 / 损毁减少）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 获取当前库存
            cursor.execute("SELECT total_stock, available_stock FROM books WHERE id = %s", (book_id,))
            row = cursor.fetchone()
            if not row:
                return {'status': 'error', 'message': '图书不存在'}

            old_total, old_available = row[0], row[1]
            diff = new_total_stock - old_total
            new_available = old_available + diff

            if new_available < 0:
                return {'status': 'error', 'message': f'库存不足，当前可借库存为 {old_available}'}

            cursor.execute("UPDATE books SET total_stock = %s, available_stock = %s WHERE id = %s",
                           (new_total_stock, new_available, book_id))
            conn.commit()
            return {'status': 'success',
                    'message': f'库存已更新：{old_total} → {new_total_stock}，可借库存 {new_available}'}
    finally:
        conn.close()

def get_all_users():
    """管理员查看所有用户"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            cursor.execute("""
                SELECT id, username, real_name, role, status, created_at
                FROM users
                ORDER BY id
            """)
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'id': row[0],
                    'username': row[1],
                    'real_name': row[2],
                    'role': row[3],
                    'status': row[4],
                    'created_at': row[5].strftime('%Y-%m-%d %H:%M:%S') if row[5] else None
                })
            return {'status': 'success', 'data': result}
    finally:
        conn.close()

def toggle_user_status(user_id, status):
    """管理员启用/禁用用户"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            cursor.execute("UPDATE users SET status = %s WHERE id = %s", (status, user_id))
            if cursor.rowcount == 0:
                return {'status': 'error', 'message': '用户不存在'}
            conn.commit()
            return {'status': 'success', 'message': f'用户状态已更新为 {status}'}
    finally:
        conn.close()

def get_overdue_users():
    """查看逾期未还书的用户（用于决定是否禁用）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            sql = """
                SELECT DISTINCT
                    u.id,
                    u.username,
                    u.real_name,
                    COUNT(br.id) as overdue_count,
                    GROUP_CONCAT(b.title SEPARATOR '、') as overdue_books
                FROM users u
                JOIN borrow_records br ON u.id = br.user_id
                JOIN books b ON br.book_id = b.id
                WHERE br.status = '借出' AND br.due_date < NOW()
                GROUP BY u.id
            """
            cursor.execute(sql)
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'id': row[0],
                    'username': row[1],
                    'real_name': row[2],
                    'overdue_count': row[3],
                    'overdue_books': row[4]
                })
            return {'status': 'success', 'data': result}
    finally:
        conn.close()

def handle_login(username, password):
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            sql = "SELECT id, username, role, real_name, status FROM users WHERE username=%s AND password=%s"
            cursor.execute(sql, (username, password))
            row = cursor.fetchone()
            if not row:
                return {'status': 'error', 'message': '用户名或密码错误'}
            if row[4] == 'disabled':
                return {'status': 'error', 'message': '账号已被禁用，请联系管理员'}
            return {
                'status': 'success',
                'data': {
                    'id': row[0],
                    'username': row[1],
                    'role': row[2],
                    'real_name': row[3]
                }
            }
    finally:
        conn.close()


# ==========================================
# 3. 图书管理功能
# ==========================================

def add_book(isbn, title, author, total_stock):
    """管理员添加图书"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 检查 ISBN 是否已存在
            cursor.execute("SELECT id FROM books WHERE isbn = %s", (isbn,))
            if cursor.fetchone():
                return {'status': 'error', 'message': f'ISBN {isbn} 已存在'}

            sql = "INSERT INTO books (isbn, title, author, total_stock, available_stock) VALUES (%s, %s, %s, %s, %s)"
            cursor.execute(sql, (isbn, title, author, total_stock, total_stock))
            conn.commit()
            return {'status': 'success', 'message': f'图书《{title}》添加成功', 'data': {'id': cursor.lastrowid}}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()


def delete_book(book_id):
    """管理员删除图书（检查是否被借出）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 检查是否有未归还的借阅记录
            cursor.execute("SELECT id FROM borrow_records WHERE book_id = %s AND status = '借出'", (book_id,))
            if cursor.fetchone():
                return {'status': 'error', 'message': '该书尚有借出记录，无法删除'}

            cursor.execute("DELETE FROM books WHERE id = %s", (book_id,))
            if cursor.rowcount == 0:
                return {'status': 'error', 'message': '图书不存在'}
            conn.commit()
            return {'status': 'success', 'message': '图书删除成功'}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()


def update_book_stock(book_id, new_total_stock):
    """管理员修改库存（新购增加 / 损毁减少）"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            # 获取当前库存
            cursor.execute("SELECT total_stock, available_stock FROM books WHERE id = %s", (book_id,))
            row = cursor.fetchone()
            if not row:
                return {'status': 'error', 'message': '图书不存在'}

            old_total, old_available = row[0], row[1]
            diff = new_total_stock - old_total
            new_available = old_available + diff

            if new_available < 0:
                return {'status': 'error', 'message': f'库存不足，当前可借库存为 {old_available}'}

            cursor.execute("UPDATE books SET total_stock = %s, available_stock = %s WHERE id = %s",
                           (new_total_stock, new_available, book_id))
            conn.commit()
            return {'status': 'success',
                    'message': f'库存已更新：{old_total} → {new_total_stock}，可借库存 {new_available}'}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()


# ==========================================
# 4. 用户管理功能
# ==========================================

def get_all_users():
    """管理员查看所有用户"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            cursor.execute("""
                           SELECT id, username, real_name, role, status, created_at
                           FROM users
                           ORDER BY id
                           """)
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'id': row[0],
                    'username': row[1],
                    'real_name': row[2],
                    'role': row[3],
                    'status': row[4],
                    'created_at': row[5].strftime('%Y-%m-%d %H:%M:%S') if row[5] else None
                })
            return {'status': 'success', 'data': result}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()


def toggle_user_status(user_id, status):
    """管理员启用/禁用用户"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            cursor.execute("UPDATE users SET status = %s WHERE id = %s", (status, user_id))
            if cursor.rowcount == 0:
                return {'status': 'error', 'message': '用户不存在'}
            conn.commit()
            return {'status': 'success', 'message': f'用户状态已更新为 {status}'}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()


def get_overdue_users():
    """查看逾期未还书的用户"""
    conn = get_connection()
    try:
        with conn.cursor() as cursor:
            sql = """
                  SELECT DISTINCT u.id, \
                                  u.username, \
                                  u.real_name, \
                                  COUNT(br.id)                        as overdue_count, \
                                  GROUP_CONCAT(b.title SEPARATOR '、') as overdue_books
                  FROM users u
                           JOIN borrow_records br ON u.id = br.user_id
                           JOIN books b ON br.book_id = b.id
                  WHERE br.status = '借出' \
                    AND br.due_date < NOW()
                  GROUP BY u.id \
                  """
            cursor.execute(sql)
            rows = cursor.fetchall()
            result = []
            for row in rows:
                result.append({
                    'id': row[0],
                    'username': row[1],
                    'real_name': row[2],
                    'overdue_count': row[3],
                    'overdue_books': row[4]
                })
            return {'status': 'success', 'data': result}
    except Exception as e:
        return {'status': 'error', 'message': str(e)}
    finally:
        conn.close()