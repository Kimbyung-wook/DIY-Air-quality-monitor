"""TLS 1.2 test server for the tls_dynbuf host test. SSLObject + MemoryBIO so the TCP
chunking of every record is under our control."""
import socket, ssl, sys, threading, time, os

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4433

ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
ctx.minimum_version = ssl.TLSVersion.TLSv1_2
ctx.maximum_version = ssl.TLSVersion.TLSv1_2
ctx.load_cert_chain(os.path.join(os.getcwd(), "certs", 'chain.pem'), os.path.join(os.getcwd(), "certs", 'leaf.key'))


def pattern(n):
    return bytes(i % 251 for i in range(n))


def serve(sock):
    inc, out = ssl.MemoryBIO(), ssl.MemoryBIO()
    obj = ctx.wrap_bio(inc, out, server_side=True)

    def flush():
        d = out.read()
        if d:
            sock.sendall(d)

    def pull():
        d = sock.recv(65536)
        if not d:
            raise EOFError
        inc.write(d)

    try:
        while True:
            try:
                obj.do_handshake()
                break
            except ssl.SSLWantReadError:
                flush()
                pull()
        flush()
        buf = b''
        while True:
            while b'\n' not in buf:
                try:
                    buf += obj.read(65536)
                except ssl.SSLWantReadError:
                    flush()
                    pull()
            line, buf = buf.split(b'\n', 1)
            f = line.decode().split()
            if f[0] == 'B':  # one record of n bytes
                obj.write(pattern(int(f[1])))
                flush()
            elif f[0] == 'M':  # k records of n bytes in one TCP send
                k, n = int(f[1]), int(f[2])
                p = pattern(k * n)
                for i in range(k):
                    obj.write(p[i * n:(i + 1) * n])
                flush()
            elif f[0] == 'S':  # one record in 1..3 byte TCP pieces
                obj.write(pattern(int(f[1])))
                d = out.read()
                i = 0
                step = 1
                while i < len(d):
                    sock.sendall(d[i:i + step])
                    i += step
                    step = step % 3 + 1
                    if i < 40 or i % 512 == 0:
                        time.sleep(0.002)
            elif f[0] == 'P':  # 2 header bytes, pause > client read timeout, rest
                obj.write(pattern(int(f[1])))
                d = out.read()
                sock.sendall(d[:2])
                time.sleep(1.0)
                sock.sendall(d[2:])
            elif f[0] == 'E':  # client sends n bytes; answer with count
                n = int(f[1])
                while len(buf) < n:
                    try:
                        buf += obj.read(65536)
                    except ssl.SSLWantReadError:
                        flush()
                        pull()
                data, buf = buf[:n], buf[n:]
                ok = all(b == (i % 251) for i, b in enumerate(data)) or set(data) == {1}
                obj.write(('OK %d\n' % n if ok else 'BAD\n').encode())
                flush()
    except (EOFError, ConnectionError, ssl.SSLError, OSError):
        pass
    finally:
        sock.close()


ls = socket.socket()
ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
ls.bind(('127.0.0.1', PORT))
ls.listen(50)
print('ready', PORT, flush=True)
while True:
    s, _ = ls.accept()
    threading.Thread(target=serve, args=(s,), daemon=True).start()
