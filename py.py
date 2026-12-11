#!/usr/bin/python3
from contextlib import closing
import MySQLdb
import MySQLdb.constants.ER as ER
import multiprocessing as mp
import os
import time
import sys

SOURCES = 10
STRUCTS = 500

def deadlock(cur, q, params):
    for x in range(3):
        try:
            cur.execute(q, params)
        except MySQLdb.Error as e:
            if e.args[0] not in (ER.LOCK_DEADLOCK, ER.AUTOINC_READ_FAILED):
                print(f"Error: {q}:\n\t{params}\n\t{e}")
                break
            time.sleep(.1)
        else:
            if x > 1:
                print(x)
            return

def do_work(cur):
    pid = os.getpid()

    for x in range(SOURCES):
        deadlock(cur, 'INSERT INTO source(src) VALUES (%s)', ('tty_xyz%d_%d.c' % (pid, x),))

    for x in range(STRUCTS):
        deadlock(cur, '''INSERT INTO
            struct(type, name, attrs, packed, inMacro, src, begLine, begCol, endLine, endCol)
            SELECT %s, %s, %s, %s, %s, id, %s, %s, %s, %s FROM source WHERE src=%s''',
                    ('s', 'str%d_%d' % (pid, x), '', 0, 0, 10 + x, 1, 11 + x, 1,
                     'tty_xyz%d_%d.c' % (pid, x % SOURCES)))

#    for x in range(20):
#        deadlock(cur, '''INSERT INTO
#            member(name, struct, begLine, begCol, endLine, endCol)
#            SELECT %s, struct.id, %s, %s, %s, %s FROM struct
#                    LEFT JOIN source ON struct.src=source.id
#                    WHERE source.src=%s AND begLine=%s AND begCol=%s AND name=%s''',
#                    ('mem%d_%d' % (pid, x), 20, 1, 21, 1, 'tty_xyz%d_%d.c' % (pid, x % 10),
#                     10, 1, 'str%d_%d' % (pid, x % 10)))
#
#    for x in range(50):
#        cur.execute('''SELECT member.id FROM member
#            LEFT JOIN struct ON member.struct=struct.id
#            LEFT JOIN source ON struct.src=source.id
#            WHERE member.name=%s AND member.begLine=%s AND member.begCol=%s AND
#            struct.name=%s AND struct.begLine=%s AND struct.begCol=%s AND source.src=%s
#            LOCK IN SHARE MODE INTO @member_id''',
#                    ('mem%d_%d' % (pid, x % 20), 20, 1, 'str%d_%d' % (pid, x % 10), 10, 1,
#                     'tty_xyz%d_%d.c' % (pid, x % 10)))
#        cur.execute('''INSERT INTO
#            `use`(member, src, begLine, begCol, endLine, endCol, `load`, implicit)
#            SELECT @member_id, id, %s, %s, %s, %s, %s, %s FROM source WHERE src=%s''',
#                    (30+x, 1, 31+x, 1, 0, 0, 'tty_xyz%d_%d.c' % (pid, x % 10)))

def db_work():
    try:
        with closing(MySQLdb.connect(
            host="localhost",
            port=3306,
            database="clang_struct",
            user="clang_struct",
            password="pass")) as db:
            with closing(db.cursor()) as cur:
                do_work(cur)
            db.commit();
    except MySQLdb.Error as e:
          print(f"Error0: {e}")
          sys.exit(1);

with mp.Pool() as pool:
    count = os.cpu_count()
    print(f"Running {count} processes")
    for res in [ pool.apply_async(db_work) for i in range(count) ]:
        res.get()
