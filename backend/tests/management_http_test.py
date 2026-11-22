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
        assert sum(len(operations) for operations in contract['paths'].values())==40
        for path in ['/api/me','/api/transactions','/api/admin/users']:request(path,user=None,expected=401)
        request('/api/me',headers={'Authorization':'Bearer '+'a'*64},expected=401)
        request('/api/auth/login','POST',{'username':'alice','password':'incorrect'},user=None,expected=401)
        assert login('alice')['role']=='admin'
        assert login('bob')['role']=='user'
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            concurrent_logins=list(pool.map(lambda _:request('/api/auth/login','POST',{'username':'bob','password':password},user=None),range(4)))
        assert len({x['token'] for x in concurrent_logins})==4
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
        # Budget Wrapped: one month's expenses (positive), owned limits, account isolation.
        wrapped=request('/api/wrapped?month=2026-11')
        assert wrapped['year']==2026 and wrapped['month']==11 and wrapped['monthly_budget_cents']==10000
        assert wrapped['categories']==[{'name':'Groceries','limit_cents':5000}]
        assert [(t['merchant'],t['category'],t['amount_cents'],t['date']) for t in wrapped['transactions']]==[('Existing data','Uncategorized',100,'2026-11-01'),('Updated groceries','Groceries',3200,'2026-11-06')]
        assert request('/api/wrapped?month=2026-10')['transactions']==[{'merchant':'Prior month','category':'Uncategorized','amount_cents':900,'date':'2026-10-31'}]
        bob_wrapped=request('/api/wrapped?month=2026-11',user='bob')
        assert bob_wrapped['monthly_budget_cents']==0 and bob_wrapped['categories']==[]
        assert [t['merchant'] for t in bob_wrapped['transactions']]==['Bob only']
        assert request('/api/wrapped?month=2026-09')['transactions']==[]
        for query in ['','?month=2026-13','?month=0000-01','?month=2026-1']:
            request('/api/wrapped'+query,expected=400)
        request('/api/wrapped?month=2026-11',user=None,expected=401)
        stop();start()
        assert request('/api/finance?month=2026-11')==summary
        # Budget Wrapped: every row of one month, date order, signed cents, per account.
        wrapped=request('/api/wrapped/details?month=2026-11')
        assert wrapped['budget_cents']==10000 and wrapped['budget_configured'] and not wrapped['truncated']
        assert wrapped['categories']==[{'id':cat,'name':'Groceries','limit_cents':5000}]
        assert [(t['name'],t['date'],t['amount_cents'],t['category_id'],t['category']) for t in wrapped['transactions']]==[
            ('Existing data','2026-11-01',-100,None,'Uncategorized'),
            ('Updated groceries','2026-11-06',-3200,cat,'Groceries'),
            ('Pay','2026-11-06',12000,None,'Uncategorized')]
        assert [t['name'] for t in request('/api/wrapped/details?month=2026-10')['transactions']]==['Prior month']
        other=request('/api/wrapped/details?month=2026-11',user='bob')
        assert not other['budget_configured'] and other['categories']==[]
        assert [t['name'] for t in other['transactions']]==['Bob only']
        for query in ['','?month=2026-13','?month=0000-01','?month=2026-1']:
            request('/api/wrapped/details'+query,expected=400)
        request('/api/wrapped/details?month=2026-11',user=None,expected=401)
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
        # New teammate pages: persistent owner-scoped state and revision conflicts.
        plan_path='/api/student-hub'
        assert request(plan_path)=={'revision':0,'years':[]}
        for path_new in [plan_path,'/api/debts']:request(path_new,user=None,expected=401)
        years=[{'start_year':2026,'semesters':[{'name':'Fall 2026','flat_tuition_cents':0,'university_balance_cents':-200,'courses':[{'code':'ELEC376','name':'Software','credits_milli':3500,'tuition_cents':250000}],'fees':[{'name':'Books','amount_cents':12000}],'funding':[{'name':'Award','amount_cents':50000}]}]}]
        plan=request(plan_path,'PUT',{'revision':0,'years':years})
        assert plan=={'revision':1,'years':years}
        assert request(plan_path,user='bob')=={'revision':0,'years':[]}
        request(plan_path,'PUT',{'revision':0,'years':[]},expected=409)
        assert request(plan_path)==plan
        for invalid in [{'revision':True,'years':[]},{'revision':1,'years':[dict(years[0],start_year=0)]},{'revision':1,'years':years*2},{'revision':1,'years':years,'username':'bob'},{'revision':1,'years':{}}]:
            request(plan_path,'PUT',invalid,expected=400)
        import copy
        broken=copy.deepcopy(years);broken[0]['semesters'][0]['courses'][0]['tuition_cents']=1.5
        request(plan_path,'PUT',{'revision':1,'years':broken},expected=400)
        assert request(plan_path)==plan
        # A normal plan can exceed 8KB, but the dedicated 64KB boundary still applies.
        large=copy.deepcopy(years)
        large[0]['semesters'][0]['courses']=[dict(years[0]['semesters'][0]['courses'][0],name='x'*200) for _ in range(40)]
        assert len(json.dumps({'revision':1,'years':large}))>8192
        assert request(plan_path,'PUT',{'revision':1,'years':large})['revision']==2
        plan=request(plan_path,'PUT',{'revision':2,'years':years})
        request(plan_path,'PUT',raw=b'x'*65537,expected=413)
        draft={'friend':'Test friend','note':'Shared lunch','date':'2026-11-16','amount_cents':2450}
        debt=request('/api/debts','POST',draft,expected=201);debt_path=f"/api/debts/{debt['id']}"
        assert request(debt_path)==debt
        assert request('/api/debts')==[debt]
        assert request('/api/debts',user='bob')==[]
        request(debt_path,user='bob',expected=404)
        request(debt_path,'DELETE',user='bob',expected=404)
        for change in [{'amount_cents':0},{'amount_cents':True},{'amount_cents':1.5},{'date':'2026-02-30'},{'friend':' '},{'username':'bob'},{'note':'x'*1001}]:
            request('/api/debts','POST',dict(draft,**change),expected=400)
        request('/api/debts?limit=0',expected=400)
        assert request('/api/debts?limit=1&offset=1')==[]
        negative=request('/api/debts','POST',dict(draft,amount_cents=-300),expected=201)
        assert request('/api/debts?limit=1')[0]['id']==negative['id']
        # Concurrent plan saves must not silently discard either writer.
        def write_plan(_):
            req=urllib.request.Request(root+plan_path,data=json.dumps({'revision':plan['revision'],'years':years}).encode(),method='PUT',headers={'Authorization':'Bearer '+tokens['alice'],'Content-Type':'application/json','X-Budgy-Request':'1'})
            try:
                with urllib.request.urlopen(req,timeout=15) as response:return response.status
            except urllib.error.HTTPError as error:return error.code
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:assert sorted(pool.map(write_plan,range(2)))==[200,409]
        stop();start()
        assert request(plan_path)['years']==years
        assert request(debt_path)==debt
        request(debt_path,'DELETE',expected=204);request(debt_path,expected=404)
        request(f"/api/debts/{negative['id']}",'DELETE',expected=204)
        # The detailed view must signal a partial month at the exact row boundary.
        with sqlite3.connect(database) as db:
            db.executemany("INSERT INTO transactions(name,date,amount_cents,user_id) VALUES('Wrapped capacity fixture','2025-01-01',-1,'alice')",[()]*10000)
        capacity=request('/api/wrapped/details?month=2025-01')
        assert len(capacity['transactions'])==10000 and not capacity['truncated']
        with sqlite3.connect(database) as db:
            db.execute("INSERT INTO transactions(name,date,amount_cents,user_id) VALUES('Wrapped capacity fixture','2025-01-01',-1,'alice')")
        capacity=request('/api/wrapped/details?month=2025-01')
        assert len(capacity['transactions'])==10000 and capacity['truncated']
        assert request('/api/wrapped/details?month=2025-01',user='bob')['transactions']==[]
        with sqlite3.connect(database) as db:db.execute("DELETE FROM transactions WHERE user_id='alice' AND name='Wrapped capacity fixture' AND date='2025-01-01'")
        # Profile images live in the server database, never a per-computer path.
        import base64
        avatar_path='/api/profile/avatar'
        empty_avatar={'avatar':None}
        red={'width':1,'height':1,'rgba_base64':base64.b64encode(bytes([255,0,0,255])).decode()}
        blue={'width':1,'height':1,'rgba_base64':base64.b64encode(bytes([0,0,255,255])).decode()}
        request(avatar_path,user=None,expected=401)
        request(avatar_path,'PUT',red,user=None,expected=401)
        assert request(avatar_path)==empty_avatar
        assert request(avatar_path,'PUT',red)=={'avatar':red}
        assert request(avatar_path,user='bob')==empty_avatar
        assert request(avatar_path+'?username=bob')=={'avatar':red}
        for changes in [{'width':True},{'width':0},{'width':97},{'height':1.5},{'rgba_base64':'not base64'},{'rgba_base64':'AAAA'},{'rgba_base64':'/wAA/w=A'},{'username':'bob'},{'path':'/tmp/image.png'}]:
            request(avatar_path,'PUT',dict(red,**changes),expected=400)
        assert request(avatar_path)=={'avatar':red}
        large_avatar={'width':96,'height':96,'rgba_base64':base64.b64encode(bytes([255,0,0,255])*96*96).decode()}
        assert len(json.dumps(large_avatar))>8192
        assert request(avatar_path,'PUT',large_avatar)=={'avatar':large_avatar}
        assert request(avatar_path,'PUT',blue,user='bob')=={'avatar':blue}
        request(avatar_path,'PUT',raw=b'x'*65537,expected=413)
        with sqlite3.connect(database) as db:
            assert db.execute("SELECT width,height,rgba_base64 FROM auth_avatars WHERE username='alice'").fetchone()==(96,96,large_avatar['rgba_base64'])
        stop();start()
        assert request(avatar_path)=={'avatar':large_avatar}
        assert request(avatar_path,user='bob')=={'avatar':blue}
        request(avatar_path,'DELETE',user='bob',expected=204)
        assert request(avatar_path,user='bob')==empty_avatar
        assert request(avatar_path)=={'avatar':large_avatar}
        request(avatar_path,'DELETE',expected=204)
        assert request(avatar_path)==empty_avatar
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
