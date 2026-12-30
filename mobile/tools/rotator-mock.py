#!/usr/bin/env python3
"""A stand-in for an antenna rotator behind the interfaces OksaSDR speaks (roadmap 184).

    rotator-mock.py KIND PORT [AZIMUTH] [--bind 127.0.0.1] [--speed 6]
                    [--manual] [--blocked TEXT] [--fault TEXT] [--stuck] [--mute]

KIND: web (Sergio Landoni LU7YS's controller, HTTP and JSON), pst
(PstRotator, UDP; answers to PORT + 1), hamlib (rotctld, TCP), greenheron
(Green Heron's GH Everywhere, TCP). It turns --speed degrees a second.

--manual: a web controller whose turn must be renewed, or it stops (ttl).
--blocked: turns are refused with that reason. --fault: a web controller's
fault. --stuck: it takes the turn but never moves. --mute: never answers.
Every turn and stop asked is printed with its time.
"""
import argparse
import http.server
import json
import re
import socket
import socketserver
import sys
import threading
import time

p=argparse.ArgumentParser(); p.add_argument('kind'); p.add_argument('port',type=int); p.add_argument('az',type=float,nargs='?',default=120)
p.add_argument('--bind',default='127.0.0.1'); p.add_argument('--fault',default='ninguna'); p.add_argument('--blocked',default=''); p.add_argument('--mute',action='store_true'); p.add_argument('--stuck',action='store_true'); p.add_argument('--manual',action='store_true'); p.add_argument('--ints',action='store_true',help='yes and no as 1 and 0'); p.add_argument('--speed',type=float,default=6)
a=p.parse_args()
class R:
    az=a.az; target=None; until=0; moving=False; direction=''; done=False; log=[]
def say(*x): print(f'{time.time()%1000:.2f}',*x,flush=True)
def run():
    last=time.time()
    while True:
        time.sleep(.05); now=time.time(); dt=now-last; last=now
        if R.target is not None and a.manual and now>R.until: say('ttl over, stopped at',round(R.az,1)); R.target=None
        if R.target is None or a.stuck: R.moving=False; continue
        d=R.target-R.az; step=a.speed*dt
        R.moving=abs(d)>.3; R.direction='CW' if d>0 else 'CCW'
        if abs(d)<=step: R.az=R.target; R.target=None; R.moving=False; R.done=True; say('there',R.az)
        else: R.az+=step if d>0 else -step
threading.Thread(target=run,daemon=True).start()
def goto(az,ttl=650):
    if R.target!=az: say('goto',az); R.done=False
    R.target=az; R.until=time.time()+ttl/1000
def stop(): say('STOP at',round(R.az,1)); R.target=None
def ints(o): return {k:ints(v) for k,v in o.items()} if isinstance(o,dict) else int(o) if isinstance(o,bool) else o
if a.kind=='web':
    class H(http.server.BaseHTTPRequestHandler):
        protocol_version='HTTP/1.1'
        def log_message(self,*x): pass
        def out(self,o):
            b=json.dumps(ints(o) if a.ints else o).encode(); self.send_response(200); self.send_header('Content-Type','application/json'); self.send_header('Content-Length',str(len(b))); self.end_headers(); self.wfile.write(b)
        def do_GET(self):
            if a.mute: time.sleep(9); return
            self.out({'pos':{'az':round(R.az,1),'lim_ccw_az':320,'lim_cw_az':177},'adc':{'valid':True,'moving':R.moving},'main':{'on':True,'ready':True},
                      'state':{'name':'GIRANDO' if R.moving else 'DETENIDO','dir':R.direction,'fault':a.fault},
                      'mode':{'goto_allowed':not a.blocked,'goto_block':a.blocked,'goto_autonomous':not a.manual,'manual_allowed':True},
                      'goto':{'active':R.target is not None,'done':R.done,'az':R.target}})
        def do_POST(self):
            c=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
            R.log.append(c)
            if c['act']=='goto':
                if a.blocked: return self.out({'accepted':False,'reason':'blocked','message':a.blocked})
                goto(c['az'],c.get('ttl',650))
            elif c['act']=='stop': stop()
            self.out({'accepted':True,'reason':'','message':''})
    class S(http.server.ThreadingHTTPServer): daemon_threads=True
    S((a.bind,a.port),H).serve_forever()
elif a.kind=='pst':
    s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.bind((a.bind,a.port))
    while True:
        d,who=s.recvfrom(2000); d=d.decode()
        if a.mute: continue
        back=(who[0],a.port+1)
        if 'AZ?' in d: s.sendto(f'AZ:{round(R.az)}\r'.encode(),back)
        if 'TGA?' in d: s.sendto(f'TGA:{round(R.target if R.target is not None else R.az)}\r'.encode(),back)
        m=re.search(r'<AZIMUTH>([\d.]+)<',d)
        if m: goto(float(m[1]))
        if '<STOP>1' in d: stop()
elif a.kind=='hamlib':
    class H(socketserver.StreamRequestHandler):
        def handle(self):
            for l in self.rfile:
                l=l.decode().strip()
                if l=='p': self.wfile.write(f'{R.az:.6f}\n0.000000\n'.encode())
                elif l.startswith('P'):
                    if a.blocked: self.wfile.write(b'RPRT -9\n'); continue
                    goto(float(l.split()[1])); self.wfile.write(b'RPRT 0\n')
                elif l=='S': stop(); self.wfile.write(b'RPRT 0\n')
    class S(socketserver.ThreadingTCPServer): allow_reuse_address=True; daemon_threads=True
    S((a.bind,a.port),H).serve_forever()
elif a.kind=='greenheron':
    U='\x1f'
    class H(socketserver.BaseRequestHandler):
        def handle(self):
            q=self.request; q.sendall(f'ADD{U}Tower\r\n'.encode()); q.settimeout(.05); buf=b''; last=0
            while True:
                if time.time()-last>.95: last=time.time(); q.sendall(f'POINT{U}Tower{U}{R.az:.1f}{U}0{U}0\r\n'.encode())
                try: d=q.recv(500)
                except TimeoutError: continue
                if not d: return
                buf+=d
                while b'\r' in buf:
                    l,buf=buf.split(b'\r',1); l=l.strip(); f=l.decode().split(U); say('got',f)
                    if f[0]=='TURN': goto(float(f[2]))
    class S(socketserver.ThreadingTCPServer): allow_reuse_address=True; daemon_threads=True
    S((a.bind,a.port),H).serve_forever()
