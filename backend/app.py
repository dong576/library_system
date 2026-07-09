# backend/app.py
from flask import Flask, request, jsonify
from flask_cors import CORS
from db import *

app = Flask(__name__)
CORS(app)  # 允许跨域（Postman 不需要，但以后若 Qt 改用 HTTP 时会用到）

@app.route('/login', methods=['POST'])
def login():
    data = request.get_json()
    username = data.get('username')
    password = data.get('password')
    if not username or not password:
        return jsonify({'status': 'error', 'message': '缺少用户名或密码'}), 400
    result = handle_login(username, password)
    return jsonify(result)

@app.route('/search', methods=['POST'])
def search():
    data = request.get_json()
    keyword = data.get('keyword', '')
    print(f"收到搜索关键词: '{keyword}'")   # 这行会打印到 Flask 控制台
    result = search_books(keyword)
    return jsonify(result)

@app.route('/borrowers', methods=['POST'])
def get_borrowers():
    data = request.get_json()
    title = data.get('title', '')
    if not title.strip():
        return jsonify({'status': 'error', 'message': '请输入书名'}), 400
    result = get_borrowers_by_book(title)
    return jsonify(result)

@app.route('/borrow', methods=['POST'])
def borrow():
    data = request.get_json()
    book_id = data.get('book_id')
    user_id = data.get('user_id')
    if not book_id or not user_id:
        return jsonify({'status': 'error', 'message': '缺少 book_id 或 user_id'}), 400
    result = borrow_book(book_id, user_id)
    return jsonify(result)

@app.route('/return', methods=['POST'])
def return_book_route():
    data = request.get_json()
    record_id = data.get('record_id')
    if not record_id:
        return jsonify({'status': 'error', 'message': '缺少 record_id'}), 400
    result = return_book(record_id)
    return jsonify(result)

@app.route('/my_borrows', methods=['POST'])
def my_borrows():
    data = request.get_json()
    user_id = data.get('user_id')
    if not user_id:
        return jsonify({'status': 'error', 'message': '缺少 user_id'}), 400
    result = get_my_borrows(user_id)
    return jsonify(result)

if __name__ == '__main__':
    app.run(debug=True, port=5000)