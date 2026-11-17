"""Run the real-HTTP suite, additionally checking successful JSON exchanges against OpenAPI.
Usage: python validate_api_contract.py SERVER INITIALIZER BACKEND_SOURCE
Requires jsonschema (test dependency only).
"""
import json
from pathlib import Path
import re
import runpy
import sys
import urllib.parse
import urllib.request
import jsonschema

source = Path(sys.argv[3])
contract = json.loads((source / 'web/openapi.json').read_text())
# OpenAPI 3.0 nullable is represented as a JSON Schema union for validation.
def normalize(value):
    if isinstance(value, list):
        return [normalize(v) for v in value]
    if not isinstance(value, dict):
        return value
    out = {k: normalize(v) for k, v in value.items() if k != 'nullable'}
    if value.get('nullable') and 'type' in out:
        out['type'] = [out['type'], 'null']
    return out

schemas = normalize(contract['components']['schemas'])
operations = set()
def validate(value, schema):
    document = {**normalize(schema), 'components': {'schemas': schemas}}
    jsonschema.Draft4Validator(document, format_checker=jsonschema.FormatChecker()).validate(value)

original = urllib.request.urlopen
class CheckedResponse:
    def __init__(self, response, request, operation):
        self.response, self.request, self.operation = response, request, operation
    def __getattr__(self, name):
        return getattr(self.response, name)
    def read(self, *args):
        body = self.response.read(*args)
        result = self.operation['responses'][str(self.response.status)]
        if 'content' in result:
            validate(json.loads(body), result['content']['application/json']['schema'])
        else:
            assert not body, 'No-content response included a body'
        if 'requestBody' in self.operation:
            validate(json.loads(self.request.data), self.operation['requestBody']['content']['application/json']['schema'])
        operations.add(self.operation['operationId'])
        return body
    def __enter__(self):
        return self
    def __exit__(self, *args):
        self.response.close()

def checked(request, *args, **kwargs):
    response = original(request, *args, **kwargs)
    path = urllib.parse.urlsplit(request.full_url).path
    for template, methods in contract['paths'].items():
        pattern = re.sub(r'\{[^}]+\}', '[^/]+', template)
        if re.fullmatch(pattern, path):
            operation = methods.get(request.get_method().lower())
            if operation:
                return CheckedResponse(response, request, operation)
    return response

urllib.request.urlopen = checked
runpy.run_path(str(source / 'tests/management_http_test.py'), run_name='__main__')
expected = {operation['operationId'] for methods in contract['paths'].values() for operation in methods.values()}
assert operations == expected, f'Unexercised operations: {expected - operations}'
print(f'All {len(operations)} API operations matched their request/response schemas over real HTTP.')
