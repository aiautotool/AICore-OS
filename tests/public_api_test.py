import http.client
import json
import sys
import threading
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from public_api import gateway

class Upstream(BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(self,*args): pass
    def do_GET(self):
        self.server.calls.append((self.path,self.headers.get('Authorization')))
        body=b'{"data":[]}'
        self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
    def do_POST(self):
        self.server.calls.append((self.path,self.headers.get('Authorization')))
        self.rfile.read(int(self.headers['Content-Length']))
        self.send_response(200);self.send_header('Content-Type','text/event-stream');self.send_header('Transfer-Encoding','chunked');self.end_headers()
        for data in [b'data: first\n\n', b'data: [DONE]\n\n']:
            self.wfile.write(f'{len(data):x}\r\n'.encode()+data+b'\r\n');self.wfile.flush()
            if data.startswith(b'data: first'): self.server.release.wait(3)
        self.wfile.write(b'0\r\n\r\n');self.wfile.flush()

class Tests(unittest.TestCase):
    def setUp(self):
        self.up=ThreadingHTTPServer(('127.0.0.1',0),Upstream);self.up.calls=[];self.up.release=threading.Event()
        self.valid=True;self.g=gateway(self.up.server_port,'key',lambda:self.valid)
        for s in (self.up,self.g): threading.Thread(target=s.serve_forever,daemon=True).start()
    def tearDown(self):
        self.up.release.set()
        for s in (self.g,self.up): s.shutdown();s.server_close()
    def request(self,path,method='GET',key='key',body=None):
        c=http.client.HTTPConnection('127.0.0.1',self.g.server_port,timeout=3)
        h={'Content-Type':'application/json'}
        if key is not None:h['Authorization']='Bearer '+key
        c.request(method,path,body=body,headers=h)
        return c,c.getresponse()
    def test_auth_and_routes(self):
        for path,key,status in [('/v1/models',None,401),('/v1/models','bad',401),('/api/state','key',404),('/system/hardware','key',404),('/','key',404),('/v1/models?x=1','key',404)]:
            c,r=self.request(path,key=key);self.assertEqual(r.status,status);r.read();c.close()
        self.assertEqual(self.up.calls,[])
        c,r=self.request('/v1/models');self.assertEqual(r.status,200);self.assertEqual(json.loads(r.read()),{'data':[]});c.close();self.assertEqual(self.up.calls,[('/v1/models',None)])
        self.valid=False;c,r=self.request('/v1/models');self.assertEqual(r.status,503);r.read();c.close()
    def test_stream_and_busy(self):
        c,r=self.request('/v1/chat/completions','POST',body=b'{}');self.assertEqual(r.status,200);self.assertEqual(r.readline(),b'data: first\n')
        c2,r2=self.request('/v1/models');self.assertEqual(r2.status,429);r2.read();c2.close()
        self.up.release.set();self.assertIn(b'[DONE]',r.read());c.close()
    def test_body_cap(self):
        c,r=self.request('/v1/chat/completions','POST',body=b'x'*3073);self.assertEqual(r.status,413);r.read();c.close();self.assertEqual(self.up.calls,[])
if __name__=='__main__':unittest.main(verbosity=2)
