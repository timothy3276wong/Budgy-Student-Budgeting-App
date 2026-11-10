"""Synthetic real-HTTP acceptance tests for the C++ authentication and transaction API."""
import concurrent.futures
import json
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

server, initializer, source = sys.argv[1:]
source = Path(source)
with tempfile.TemporaryDirectory(prefix='budgy-sprint-') as temporary:
    directory=Path(temporary); database=directory/'test.db'; accounts=directory/'accounts'
    password='synthetic-test-passphrase'
    subprocess.run([initializer,str(database),str(source/'sql')],check=True,capture_output=True)
    for user in ['alice','bob']:
        subprocess.run([server,'--provision',str(accounts),user],input=password+'\n',text=True,check=True,capture_output=True)
    with sqlite3.connect(database) as db:
        db.execute("INSERT INTO transactions(name,date,amount_cents,user_id) VALUES('Existing data','2026-11-01',-100,'alice')")
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    root=f'http://127.0.0.1:{port}'
    tokens={}; count=0; process=None
    def request(path,method='GET',body=None,user='alice',expected=200,headers=None,raw=None):
        global count
        head={'X-Budgy-Request':'1'}
        if user in tokens: head['Authorization']='Bearer '+tokens[user]
        if body is not None:head['Content-Type']='application/json'
        if headers:head.update(headers)
        data=raw if raw is not None else json.dumps(body).encode() if body is not None else None
        req=urllib.request.Request(root+path,data=data,method=method,headers=head)
        try:response=urllib.request.urlopen(req,timeout=15)
        except urllib.error.HTTPError as error:response=error
        content=response.read()
        assert response.status==expected,(path,response.status,expected,content)
        assert 'WWW-Authenticate' not in response.headers
        if expected!=404:assert response.headers['Cache-Control']=='no-store'
        count+=1
        return json.loads(content) if content and response.headers.get_content_type()=='application/json' else content
    def login(user,pw=password):
        result=request('/api/auth/login','POST',{'username':user,'password':pw},user=None)
        assert len(result['token'])==64
        tokens[user]=result['token'];return result
    def start():
        global process
        process=subprocess.Popen([server,str(database),str(accounts),str(source/'web'),str(port)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(100):
            if process.poll() is not None:raise AssertionError('Server exited at startup')
            try:
                with socket.create_connection(('127.0.0.1',port),timeout=.1):return
            except OSError:time.sleep(.05)
        raise AssertionError('Server did not start')
    def stop():
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()
    try:
        start()
        for path in ['/','/app.js','/style.css','/api/health','/openapi.json']:request(path,user=None)
        contract=request('/openapi.json',user=None)
        assert contract==json.loads((source/'web/openapi.json').read_text())
        assert sum(len(operations) for operations in contract['paths'].values())==29
        for path in ['/api/me','/api/transactions','/api/admin/users']:request(path,user=None,expected=401)
        request('/api/me',headers={'Authorization':'Bearer '+'a'*64},expected=401)
        request('/api/auth/login','POST',{'username':'alice','password':'incorrect'},user=None,expected=401)
        assert login('alice')['role']=='admin'
        assert login('bob')['role']=='user'
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            concurrent=list(pool.map(lambda _:request('/api/auth/login','POST',{'username':'bob','password':password},user=None),range(4)))
        assert len({x['token'] for x in concurrent})==4
        assert request('/api/me')['username']=='alice'
        assert request('/api/transactions')[0]['name']=='Existing data'
        assert request('/api/transactions',user='bob')==[]
        with sqlite3.connect(database) as db:
            hashes=[x[0] for x in db.execute('SELECT token_hash FROM auth_sessions')]
            assert tokens['alice'] not in hashes
        request('/api/auth/register','POST',{'username':'charlie','password':password,'role':'admin'},user=None,expected=400)
        request('/api/auth/register','POST',{'username':'charlie','password':'short'},user=None,expected=400)
        assert request('/api/auth/register','POST',{'username':'charlie','password':password},user=None,expected=201)['role']=='user'
        request('/api/auth/register','POST',{'username':'charlie','password':password},user=None,expected=409)
        request('/api/admin/users',user='bob',expected=403)
        request('/api/admin/users','POST',{'username':'x','password':password},user='bob',expected=403)
        request('/api/admin/users/alice','PATCH',{'enabled':False},user='bob',expected=403)
        request('/api/admin/users','POST',{'username':'dana','password':password},expected=201)
        request('/api/admin/users?limit=abc',expected=400)
        request('/api/admin/users?offset=999999999999999999999',expected=400)
        users=request('/api/admin/users');assert len(users)==4 and all(set(x)=={'username','role','enabled'} for x in users)
        request('/api/admin/users/alice','PATCH',{'enabled':False},expected=400)
        request('/api/admin/users/bob','PATCH',{'enabled':False},expected=204)
        request('/api/me',user='bob',expected=401)
        request('/api/auth/login','POST',{'username':'bob','password':password},user=None,expected=401)
        request('/api/admin/users/bob','PATCH',{'enabled':True},expected=204)
        request('/api/me',user='bob',expected=401)
        login('bob')
        base={'name':'<script>alert(1)</script>','date':'2026-11-06','amount_cents':-2450,'category_id':None}
        request('/api/transactions','POST',base,user=None,expected=401)
        request('/api/transactions','POST',base,headers={'X-Budgy-Request':''},expected=403)
        request('/api/transactions','POST',base,headers={'Sec-Fetch-Site':'cross-site'},expected=403)
        for change in [{'user_id':'bob'},{'amount_cents':1.2},{'amount_cents':True},{'date':'2026-02-30'},{'name':''},{'category_id':'1'},{'amount_cents':10**20}]:
            request('/api/transactions','POST',dict(base,**change),expected=400)
        request('/api/transactions','POST',raw=b'[]',headers={'Content-Type':'application/json'},expected=400)
        request('/api/transactions','POST',raw=b'x'*8193,expected=413)
        created=request('/api/transactions','POST',base,expected=201);path=f"/api/transactions/{created['id']}"
        assert request(path)['amount_cents']==-2450
        for method,body in [('GET',None),('PUT',base),('DELETE',None)]:request(path,method,body,user='bob',expected=404)
        bobrow=request('/api/transactions','POST',dict(base,name='Bob only'),user='bob',expected=201)
        request(f"/api/transactions/{bobrow['id']}",expected=404) # Admin also cannot read another user's money.
        updated=dict(base,name='Updated groceries',amount_cents=-3200)
        assert request(path,'PUT',updated)['name']=='Updated groceries'
        for query in ['limit=0','limit=101','offset=-1','offset=abc','limit=999999999999999999999']:
            request('/api/transactions?'+query,expected=400)
        # Real frontend contracts: category ownership, calendar totals and persisted budgets.
        assert request('/api/categories')==[]
        cat=request('/api/categories','POST',{'name':'Groceries'},expected=201)['id']
        request('/api/categories','POST',{'name':'groceries'},expected=409)
        assert request('/api/categories',user='bob')==[]
        request('/api/transactions','POST',dict(base,category_id=cat),user='bob',expected=400)
        request('/api/finance','PUT',{'month':'2026-11','limit_cents':9000,'category_id':cat},user='bob',expected=400)
        request('/api/finance?month=2026-13',expected=400)
        request('/api/finance',expected=400)
        for value in [-1,1.1,True,10**20]:
            request('/api/finance','PUT',{'month':'2026-11','limit_cents':value},expected=400)
        request('/api/finance','PUT',{'month':'2026-11','limit_cents':10000},expected=204)
        request('/api/finance','PUT',{'month':'2026-11','limit_cents':5000,'category_id':cat},expected=204)
        assert request(path,'PUT',dict(updated,category_id=cat))['category']=='Groceries'
        income=request('/api/transactions','POST',dict(base,name='Pay',amount_cents=12000),expected=201)
        prior=request('/api/transactions','POST',dict(base,name='Prior month',date='2026-10-31',amount_cents=-900),expected=201)
        summary=request('/api/finance?month=2026-11')
        assert summary['spent_cents']==3300 and summary['income_cents']==12000
        assert summary['recorded_balance_cents']==7800 and summary['uncategorized_cents']==100
        assert summary['budget_cents']==10000 and summary['budget_configured']
        assert summary['categories']==[{'id':cat,'name':'Groceries','limit_cents':5000,'spent_cents':3200}]
        assert request('/api/finance?month=2026-10')['spent_cents']==900
        other=request('/api/finance?month=2026-11',user='bob')
        assert other['budget_cents']==0 and other['categories']==[] and other['spent_cents']==2450
        stop();start()
        assert request('/api/finance?month=2026-11')==summary
        for row in [income,prior]:request(f"/api/transactions/{row['id']}",'DELETE',expected=204)
        # All downloaded teammate modules: persisted profiles, category PATCH,
        # legacy route compatibility, atomic budgets and Megan's real goal rules.
        profile=request('/api/auth/verify')['user'];assert profile['username']=='alice' and profile['id']>0
        assert request('/categories')==request('/api/categories')
        legacy=request('/transactions','POST',dict(base,name='Legacy adapter'),expected=201)
        assert request('/transactions')[0]['id']==legacy['id']
        assert request(f"/transactions/{legacy['id']}",'PATCH',{'category_id':cat})['category']=='Groceries'
        assert request(f"/api/transactions/{legacy['id']}",'PATCH',{'category_id':None})['category_id'] is None
        request(f"/api/transactions/{legacy['id']}",'PATCH',{'category_id':cat},user='bob',expected=404)
        request(f"/api/transactions/{legacy['id']}",'DELETE',expected=204)
        old_budget=request('/api/finance?month=2026-11')
        request('/api/finance','PUT',{'month':'2026-11','limit_cents':12345,'category_limits':[{'category_id':cat,'limit_cents':1234},{'category_id':999999,'limit_cents':10}]},expected=400)
        assert request('/api/finance?month=2026-11')==old_budget
        request('/api/finance','PUT',{'month':'2026-11','limit_cents':15000,'category_limits':[{'category_id':cat,'limit_cents':6000}]},expected=204)
        assert request('/api/finance?month=2026-11')['categories'][0]['limit_cents']==6000
        configured=request('/api/categories','POST',{'name':'Transport','month':'2026-11','limit_cents':10000,'spent_cents':2200,'date':'2026-11-01'},expected=201)
        assert next(c for c in request('/api/finance?month=2026-11')['categories'] if c['id']==configured['id'])['spent_cents']==2200
        before=request('/api/categories')
        request('/api/categories','POST',{'name':'Rollback me','month':'2026-11','limit_cents':100,'spent_cents':100,'date':'2026-11-31'},expected=400)
        assert request('/api/categories')==before
        from datetime import datetime,timedelta,timezone
        today=datetime.now(timezone.utc).date();deadline=(today+timedelta(days=30)).isoformat()
        goal={'type':0,'target_cents':50000,'target_date':deadline,'category_id':None}
        saving=request('/api/goals','POST',goal,expected=201);saving_path=f"/api/goals/{saving['id']}"
        assert saving['current_cents']==0 and saving['type']==0
        assert request(saving_path)['id']==saving['id']
        assert request('/api/goals',user='bob')==[]
        for method,body in [('GET',None),('PUT',{'target_cents':60000,'target_date':deadline}),('DELETE',None)]:request(saving_path,method,body,user='bob',expected=404)
        saved=request(saving_path,'PUT',{'target_cents':60000,'target_date':deadline,'saved_cents':12000})
        assert saved['current_cents']==12000 and saved['target_cents']==60000
        for change in [{'type':3},{'type':True},{'target_cents':1.5},{'target_cents':0},{'target_date':today.isoformat()},{'target_date':'2026-02-30'},{'user_id':'bob'},{'type':1,'category_id':999999}]:
            request('/api/goals','POST',dict(goal,**change),expected=400)
        limited=request('/api/goals','POST',dict(goal,type=1,category_id=cat),expected=201)
        spending=request('/api/transactions','POST',dict(base,name='Goal spending',date=today.isoformat(),category_id=cat,amount_cents=-7300),expected=201)
        assert request(f"/api/goals/{limited['id']}")['current_cents']==7300
        general=request('/api/goals','POST',dict(goal,type=2),expected=201)
        assert request(f"/api/goals/{general['id']}")['current_cents']>=7300
        request(f"/api/goals/{limited['id']}",'PUT',{'target_cents':40000,'target_date':deadline,'saved_cents':1},expected=400)
        request('/api/goals?limit=0',expected=400)
        stop();start()
        assert request(saving_path)['current_cents']==12000
        assert request('/api/auth/verify')['user']['id']==profile['id']
        assert any(g['id']==limited['id'] for g in request('/api/goals'))
        for g in [saving,limited,general]:request(f"/api/goals/{g['id']}",'DELETE',expected=204)
        request(saving_path,expected=404)
        request(f"/api/transactions/{spending['id']}",'DELETE',expected=204)
        request('/api/auth/password','POST',{'current_password':'wrong','new_password':'new-synthetic-passphrase'},expected=401)
        request('/api/auth/password','POST',{'current_password':password,'new_password':'new-synthetic-passphrase'},expected=204)
        request('/api/me',expected=401)
        request('/api/auth/login','POST',{'username':'alice','password':password},user=None,expected=401)
        login('alice','new-synthetic-passphrase')
        stop();start()
        assert request(path)['name']=='Updated groceries' # Sessions and rows survive restart.
        assert login('alice','new-synthetic-passphrase')['role']=='admin' # Legacy import cannot reset passwords.
        request('/api/auth/logout','POST',{},expected=204)
        request('/api/me',expected=401)
        login('alice','new-synthetic-passphrase')
        with sqlite3.connect(database) as db:db.execute("UPDATE auth_sessions SET expires_at=0 WHERE username='bob'")
        request('/api/me',user='bob',expected=401)
        request(path,'DELETE',expected=204);request(path,expected=404)
        with sqlite3.connect(database) as db:db.execute('ALTER TABLE transactions RENAME TO unavailable')
        assert request('/api/transactions',expected=500)=={'error':'Database operation failed'}
        stop();start_failed=False
        # The unchanged repository startup check correctly refuses a broken schema.
        process=subprocess.Popen([server,str(database),str(accounts),str(source/'web'),str(port)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        assert process.wait(timeout=5)!=0
        print(f'{count} HTTP assertions passed: roles, registration, session expiry/revocation, owner isolation, CRUD, migration, restart, errors')
    finally:
        if process and process.poll() is None:stop()
