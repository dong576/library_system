# backend/standalone.py
import json
import sys
from db import *

def main():
    if len(sys.argv) < 2:
        print(json.dumps({'status': 'error', 'message': '缺少指令'}))
        return
    cmd = sys.argv[1]
    if cmd == 'login':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少用户名或密码'}))
            return
        result = handle_login(sys.argv[2], sys.argv[3])
        print(json.dumps(result))
    elif cmd == 'search':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少关键词'}))
            return
        keyword = sys.argv[2]
        result = search_books(keyword)
        print(json.dumps(result))
    elif cmd == 'borrowers':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少书名'}))
            return
        title = sys.argv[2]
        # 默认 False（只查未还），如果传了第三个参数且为 '1' 则查全部
        include_history = False
        if len(sys.argv) > 3 and sys.argv[3] == '1':
            include_history = True
        result = get_borrowers_by_book(title, include_history)
        print(json.dumps(result))
    elif cmd == 'borrow':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少 book_id 或 user_id'}))
            return
        book_id = int(sys.argv[2])
        user_id = int(sys.argv[3])
        result = borrow_book(book_id, user_id)
        print(json.dumps(result))
    elif cmd == 'return':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少 record_id'}))
            return
        record_id = int(sys.argv[2])
        result = return_book(record_id)
        print(json.dumps(result))
    elif cmd == 'my_borrows':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少 user_id'}))
            return
        user_id = int(sys.argv[2])
        result = get_my_borrows(user_id)
        print(json.dumps(result))
    elif cmd == 'add_book':
        if len(sys.argv) < 6:
            print(json.dumps({'status': 'error', 'message': '缺少参数：isbn title author total_stock'}))
            return
        isbn, title, author = sys.argv[2], sys.argv[3], sys.argv[4]
        total_stock = int(sys.argv[5])
        result = add_book(isbn, title, author, total_stock)
        print(json.dumps(result))

    elif cmd == 'delete_book':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少 book_id'}))
            return
        book_id = int(sys.argv[2])
        result = delete_book(book_id)
        print(json.dumps(result))

    elif cmd == 'update_stock':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少 book_id 或 new_total_stock'}))
            return
        book_id = int(sys.argv[2])
        new_total_stock = int(sys.argv[3])
        result = update_book_stock(book_id, new_total_stock)
        print(json.dumps(result))

    elif cmd == 'get_all_users':
        result = get_all_users()
        print(json.dumps(result))

    elif cmd == 'toggle_user':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少 user_id 或 status'}))
            return
        user_id = int(sys.argv[2])
        status = sys.argv[3]  # 'active' 或 'disabled'
        result = toggle_user_status(user_id, status)
        print(json.dumps(result))

    elif cmd == 'get_overdue_users':
        result = get_overdue_users()
        print(json.dumps(result))
    # ... 已有的 login, search, borrowers, borrow, return, my_borrows 分支 ...

    elif cmd == 'add_book':
        if len(sys.argv) < 6:
            print(json.dumps({'status': 'error', 'message': '缺少参数：isbn title author total_stock'}))
            return
        isbn, title, author = sys.argv[2], sys.argv[3], sys.argv[4]
        total_stock = int(sys.argv[5])
        result = add_book(isbn, title, author, total_stock)
        print(json.dumps(result))

    elif cmd == 'delete_book':
        if len(sys.argv) < 3:
            print(json.dumps({'status': 'error', 'message': '缺少 book_id'}))
            return
        book_id = int(sys.argv[2])
        result = delete_book(book_id)
        print(json.dumps(result))

    elif cmd == 'update_stock':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少 book_id 或 new_total_stock'}))
            return
        book_id = int(sys.argv[2])
        new_total_stock = int(sys.argv[3])
        result = update_book_stock(book_id, new_total_stock)
        print(json.dumps(result))

    elif cmd == 'get_all_users':
        result = get_all_users()
        print(json.dumps(result))

    elif cmd == 'toggle_user':
        if len(sys.argv) < 4:
            print(json.dumps({'status': 'error', 'message': '缺少 user_id 或 status'}))
            return
        user_id = int(sys.argv[2])
        status = sys.argv[3]  # 'active' 或 'disabled'
        result = toggle_user_status(user_id, status)
        print(json.dumps(result))

    elif cmd == 'get_overdue_users':
        result = get_overdue_users()
        print(json.dumps(result))

    else:
        print(json.dumps({'status': 'error', 'message': f'未知指令: {cmd}'}))

if __name__ == '__main__':
    main()