import requests
import threading

url = "http://127.0.0.1:5000/borrow"
payload = {"book_id": 1, "user_id": 2}

def send_request():
    resp = requests.post(url, json=payload)
    print(resp.json())

# 同时启动两个线程
t1 = threading.Thread(target=send_request)
t2 = threading.Thread(target=send_request)
t1.start()
t2.start()
t1.join()
t2.join()