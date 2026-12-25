import serial,sys,time,re
s=serial.Serial(); s.port="COM3"; s.baudrate=115200; s.timeout=.5; s.dtr=False; s.rts=False; s.open()
t=time.time(); b=b""
with open(sys.argv[1],"w",encoding="utf-8") as f:
    while time.time()-t<40:
        b+=s.read(4096)
        while b"\n" in b:
            l,b=b.split(b"\n",1); f.write(time.strftime("%H:%M:%S ")+l.decode("utf-8","replace").strip()+"\n")
s.close()
