'use strict';
const $ = id => document.getElementById(id);
let offset = 0, editing = null, current = [], busy = false;
const limit = 20;
let token = "", signedInUser = null;
function status(message, error = false) {
  $('status').textContent = message;
  $('status').dataset.error = String(error);
}
async function api(path, method = 'GET', body) {
  const response = await fetch(new URL(path.replace(/^\//, ''), location.href), {method, credentials: 'same-origin', headers: {
    'X-Budgy-Request': '1', ...(token ? {'Authorization': `Bearer ${token}`} : {}), ...(body ? {'Content-Type': 'application/json'} : {})
  }, ...(body ? {body: JSON.stringify(body)} : {})});
  if (!response.ok) {
    if (response.status === 401) { signOutLocally(); throw new Error('Invalid credentials or expired session. Please sign in.'); }
    const detail = await response.json().catch(() => ({}));
    if (detail.error) throw new Error(`${detail.error}${response.headers.get('X-Request-Id') ? ' · request ' + response.headers.get('X-Request-Id') : ''}`);
    if (response.status === 404) throw new Error('This record is no longer available. Refresh your records.');
    if (response.status === 400) throw new Error('Check the description, date, and amount.');
    throw new Error('The request could not be completed. Please try again.');
  }
  return response.status === 204 ? null : response.json();
}
function cents(value) {
  if (!/^-?\d+(\.\d{1,2})?$/.test(value)) throw new Error('Enter an amount with no more than two decimal places.');
  const negative = value.startsWith('-');
  const [whole, fraction = ''] = value.replace(/^-/, '').split('.');
  const result = Number(whole) * 100 + Number(fraction.padEnd(2, '0'));
  if (!Number.isSafeInteger(result) || result === 0 || result > 999999999999) throw new Error('Enter a non-zero amount within the supported range.');
  return negative ? -result : result;
}
function reset() {
  editing = null; $('transaction-form').reset();
  const today = new Date();
  $('date').value = [today.getFullYear(), String(today.getMonth()+1).padStart(2,'0'), String(today.getDate()).padStart(2,'0')].join('-');
  $('form-title').textContent = 'Add a transaction'; $('save').textContent = 'Add transaction'; $('cancel').hidden = true;
}
function edit(row) {
  if (busy) return;
  editing = row; $('name').value = row.name; $('date').value = row.date;
  $('amount').value = (row.amount_cents / 100).toFixed(2);
  $('form-title').textContent = 'Edit transaction'; $('save').textContent = 'Save changes'; $('cancel').hidden = false;
  $('name').focus();
}
async function load() {
  current = await api(`/api/transactions?limit=${limit}&offset=${offset}`);
  $('rows').replaceChildren();
  for (const row of current) {
    const tr = document.createElement('tr');
    for (const text of [row.date, row.name, row.category || 'Uncategorized', new Intl.NumberFormat('en-CA', {style:'currency', currency:'CAD'}).format(row.amount_cents/100)]) {
      const td = document.createElement('td'); td.textContent = text; tr.append(td);
    }
    tr.children[3].className = 'money';
    const actions = document.createElement('td');
    const editButton = document.createElement('button'); editButton.className = 'secondary'; editButton.textContent = 'Edit'; editButton.addEventListener('click', () => edit(row));
    const remove = document.createElement('button'); remove.className = 'secondary'; remove.textContent = 'Delete';
    remove.addEventListener('click', () => run(async () => {
      if (!confirm(`Delete “${row.name}”?`)) return;
      await api(`/api/transactions/${row.id}`, 'DELETE');
      if (editing?.id === row.id) reset();
      if (current.length === 1 && offset) offset -= limit;
      await load(); status('Transaction deleted.');
    }));
    actions.append(editButton, remove); tr.append(actions); $('rows').append(tr);
  }
  $('empty').hidden = current.length !== 0;
  $('previous').disabled = offset === 0; $('next').disabled = current.length < limit;
  $('page').textContent = `Page ${offset / limit + 1}`;
}
async function run(action) {
  if (busy) return;
  busy = true; $('save').disabled = true;
  try { await action(); } catch (error) { status(error.message, true); }
  finally { busy = false; $('save').disabled = false; }
}
$('transaction-form').addEventListener('submit', event => {
  event.preventDefault();
  run(async () => {
    const body = {name: $('name').value, date: $('date').value, amount_cents: cents($('amount').value), category_id: editing?.category_id ?? null};
    await api(editing ? `/api/transactions/${editing.id}` : '/api/transactions', editing ? 'PUT' : 'POST', body);
    reset(); offset = 0; await load(); status('Transaction saved.');
  });
});
$('cancel').addEventListener('click', () => { if (!busy) reset(); });
$('refresh').addEventListener('click', () => run(async () => { await load(); status('Records refreshed.'); }));
$('previous').addEventListener('click', () => run(async () => { offset = Math.max(0, offset-limit); await load(); }));
$('next').addEventListener('click', () => run(async () => { offset += limit; await load(); }));
function signOutLocally() {
  token = ''; signedInUser = null; offset = 0; current = []; reset();
  $('workspace').hidden = true; $('sign-in').hidden = false; $('logout').hidden = true;
  $('admin').hidden = true; $('rows').replaceChildren(); $('users').replaceChildren();
  $('identity').textContent = 'Sprint backend lab';
}
async function signIn() {
  const result = await api('/api/auth/login','POST',{username:$('username').value.trim(),password:$('password').value});
  token = result.token; signedInUser = result;
  $('password').value = ''; $('workspace').hidden = false; $('sign-in').hidden = true; $('logout').hidden = false;
  $('identity').textContent = `${result.username} · ${result.role}`;
  $('admin').hidden = result.role !== 'admin';
  await load(); status('Connected to the C++ backend.');
}
$('login-form').addEventListener('submit', event => {event.preventDefault(); run(signIn);});
$('register').addEventListener('click', () => run(async () => {
  await api('/api/auth/register','POST',{username:$('username').value.trim(),password:$('password').value});
  await signIn();
}));
$('logout').addEventListener('click', () => run(async () => {
  await api('/api/auth/logout','POST',{}); signOutLocally(); status('Signed out. Session revoked on the server.');
}));
async function loadUsers() {
  const users = await api('/api/admin/users'); $('users').replaceChildren();
  for (const user of users) {
    const row = document.createElement('p');
    const text = document.createElement('span'); text.textContent = `${user.username} · ${user.role} · ${user.enabled ? 'enabled' : 'disabled'} `;
    const button = document.createElement('button'); button.className='secondary'; button.textContent=user.enabled ? 'Disable' : 'Enable';
    button.disabled=user.username===signedInUser.username;
    button.addEventListener('click', () => run(async () => {
      await api(`/api/admin/users/${encodeURIComponent(user.username)}`,'PATCH',{enabled:!user.enabled}); await loadUsers();
    }));
    row.append(text,button);$('users').append(row);
  }
}
$('load-users').addEventListener('click', () => run(loadUsers));
reset();
