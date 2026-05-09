"""
Bumrad VRAD DLL - Decompiled Function Analyzer
Parses the Ghidra C export and catalogs all functions with their properties.
Cross-references against Source SDK 2013 VRAD source files.
"""

import re
import json
import os
from collections import defaultdict

DECOMPILED_PATH = r"d:\Personal\Code\bumrad_recovery_project\ghidra_project\exported\vrad_dll.dll.c"
SDK_VRAD_PATH = r"d:\Personal\Code\bumrad_recovery_project\original_valve_sdk_code\source-sdk-2013-master\src\utils\vrad"
SDK_MATHLIB_PATH = r"d:\Personal\Code\bumrad_recovery_project\original_valve_sdk_code\source-sdk-2013-master\src\mathlib"
OUTPUT_PATH = r"d:\Personal\Code\bumrad_recovery_project\bumrad_recovered\function_catalog.json"
REPORT_PATH = r"d:\Personal\Code\bumrad_recovery_project\bumrad_recovered\analysis_report.txt"

# DLL base address offset
DLL_BASE = 0x10000000

# Pattern to match function definitions with bodies
FUNC_DEF_PATTERN = re.compile(
    r'^(\w[\w\s\*]+?)\s+'           # return type
    r'(?:(__stdcall|__fastcall|__cdecl|__thiscall)\s+)?'  # calling convention
    r'(\*?\s*FUN_[0-9a-fA-F]+)'    # function name
    r'\(([^)]*)\)\s*$'             # parameters
)

# Also match named (non-FUN_) functions like _text, _DllMain, etc.
NAMED_FUNC_PATTERN = re.compile(
    r'^(\w[\w\s\*]+?)\s+'
    r'(?:(__stdcall|__fastcall|__cdecl|__thiscall)\s+)?'
    r'(\w+)'
    r'\(([^)]*)\)\s*$'
)


def parse_decompiled_functions(filepath):
    """Parse the decompiled C file and extract all function definitions with bodies."""
    functions = []
    
    with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
        lines = f.readlines()
    
    total_lines = len(lines)
    print(f"Total lines in decompiled file: {total_lines}")
    
    i = 0
    while i < total_lines:
        line = lines[i].rstrip()
        
        # Try to match a function definition
        match = FUNC_DEF_PATTERN.match(line)
        if not match:
            # Try multi-line function signature (params overflow to next line)
            if 'FUN_' in line and '(' in line and ')' not in line:
                # Accumulate lines until we find closing paren
                full_sig = line
                j = i + 1
                while j < total_lines and ')' not in lines[j]:
                    full_sig += ' ' + lines[j].strip()
                    j += 1
                if j < total_lines:
                    full_sig += ' ' + lines[j].strip()
                match = FUNC_DEF_PATTERN.match(full_sig)
        
        if match:
            return_type = match.group(1).strip()
            calling_conv = match.group(2) or ''
            func_name = match.group(3).strip()
            params = match.group(4).strip()
            
            # Check if next non-empty line is '{'
            start_line = i + 1
            j = start_line
            while j < total_lines and lines[j].strip() == '':
                j += 1
            
            if j < total_lines and lines[j].strip() == '{':
                # Found a function body - count lines until matching '}'
                brace_count = 1
                body_start = j + 1
                k = body_start
                while k < total_lines and brace_count > 0:
                    for ch in lines[k]:
                        if ch == '{':
                            brace_count += 1
                        elif ch == '}':
                            brace_count -= 1
                            if brace_count == 0:
                                break
                    k += 1
                body_end = k
                body_lines = body_end - j  # includes opening { and closing }
                
                # Extract the function body text for analysis
                body_text = ''.join(lines[j:body_end])
                
                # Analyze the body
                func_info = analyze_function_body(
                    func_name, return_type, calling_conv, params,
                    body_text, body_lines, i + 1  # 1-indexed line number
                )
                functions.append(func_info)
                
                i = body_end
                continue
        
        i += 1
    
    return functions


def analyze_function_body(name, return_type, calling_conv, params, body, line_count, start_line):
    """Analyze a function body for key patterns."""
    
    # Extract address from FUN_ name
    address = None
    addr_match = re.match(r'FUN_([0-9a-fA-F]+)', name)
    if addr_match:
        address = int(addr_match.group(1), 16)
    
    # Count key patterns
    info = {
        'name': name,
        'address': hex(address) if address else None,
        'raw_address': hex(address - DLL_BASE) if address else None,  # Without base
        'return_type': return_type,
        'calling_convention': calling_conv,
        'params': params,
        'param_count': len([p.strip() for p in params.split(',') if p.strip()]) if params and params != 'void' else 0,
        'body_lines': line_count,
        'start_line': start_line,
        'patterns': {},
        'calls_to': [],
        'string_refs': [],
        'classification': 'unknown'
    }
    
    # Pattern detection
    dot_products = len(re.findall(r'\*\s*\w+\s*\+\s*\w+\[\d\]\s*\*\s*\w+\[\d\]\s*\+\s*\w+\[\d\]\s*\*\s*\w+\[\d\]', body))
    info['patterns']['dot_products'] = dot_products
    
    fsin_count = body.count('fsin')
    fcos_count = body.count('fcos')
    info['patterns']['trig_ops'] = fsin_count + fcos_count
    
    fsqrt_count = body.count('fsqrt')
    info['patterns']['sqrt_ops'] = fsqrt_count
    
    float_ops = body.count('float') + body.count('longdouble')
    info['patterns']['float_refs'] = float_ops
    
    # File I/O
    fopen_count = body.count('_fopen') + body.count('fopen')
    fread_count = body.count('_fread') + body.count('fread')
    fwrite_count = body.count('_fwrite') + body.count('fwrite')
    info['patterns']['file_io'] = fopen_count + fread_count + fwrite_count
    
    # Memory operations
    malloc_count = body.count('malloc') + body.count('calloc') + body.count('VirtualAlloc')
    info['patterns']['memory_alloc'] = malloc_count
    
    # Threading
    thread_ops = body.count('CriticalSection') + body.count('CreateThread') + body.count('WaitForSingle')
    info['patterns']['threading'] = thread_ops
    
    # String references (look for quoted strings)
    strings = re.findall(r'"([^"]*)"', body)
    info['string_refs'] = strings[:20]  # Cap at 20
    
    # Function calls
    calls = re.findall(r'(FUN_[0-9a-fA-F]+)\s*\(', body)
    info['calls_to'] = list(set(calls))
    
    # Named function calls (SDK-like names)
    named_calls = re.findall(r'\b([A-Z][a-zA-Z]+(?:_[A-Za-z]+)*)\s*\(', body)
    info['named_calls'] = list(set(named_calls))[:20]
    
    # Classify the function
    info['classification'] = classify_function(info, body)
    
    return info


def classify_function(info, body):
    """Classify function based on its patterns."""
    
    # Very small functions (< 5 lines) are likely inlines/wrappers
    if info['body_lines'] < 5:
        return 'wrapper'
    
    # Trig-heavy = math/geometry
    if info['patterns']['trig_ops'] > 2:
        return 'math_geometry'
    
    # File I/O
    if info['patterns']['file_io'] > 0:
        return 'file_io'
    
    # Threading
    if info['patterns']['threading'] > 0:
        return 'threading'
    
    # Memory alloc heavy
    if info['patterns']['memory_alloc'] > 2:
        return 'memory_management'
    
    # Float-heavy (>50% float refs relative to body size) = likely lighting/math
    if info['patterns']['float_refs'] > info['body_lines'] * 0.3:
        return 'float_heavy'
    
    # Large functions (>100 lines) with many string refs = setup/init
    if info['body_lines'] > 100 and len(info['string_refs']) > 5:
        return 'setup_init'
    
    # Check for common string patterns
    for s in info['string_refs']:
        s_lower = s.lower()
        if any(k in s_lower for k in ['light', 'bounce', 'patch', 'sample', 'luxel']):
            return 'lighting_core'
        if any(k in s_lower for k in ['bsp', 'lump', 'face', 'vertex']):
            return 'bsp_processing'
        if any(k in s_lower for k in ['thread', 'worker']):
            return 'threading'
    
    if info['body_lines'] > 50:
        return 'complex_logic'
    
    return 'unknown'


def build_call_graph(functions):
    """Build a call graph from the function list."""
    # Map name -> function info
    func_map = {f['name']: f for f in functions}
    
    # Count how many times each function is called
    call_counts = defaultdict(int)
    for func in functions:
        for callee in func['calls_to']:
            call_counts[callee] += 1
    
    return call_counts


def find_sdk_function_names(sdk_path):
    """Extract function names from SDK source files for cross-referencing."""
    sdk_funcs = set()
    
    for dirpath in [sdk_path]:
        if not os.path.isdir(dirpath):
            continue
        for fname in os.listdir(dirpath):
            if fname.endswith(('.cpp', '.h')):
                fpath = os.path.join(dirpath, fname)
                try:
                    with open(fpath, 'r', encoding='utf-8', errors='replace') as f:
                        content = f.read()
                    # Find function definitions
                    found = re.findall(r'\b([A-Z][a-zA-Z_]+\w*)\s*\(', content)
                    sdk_funcs.update(found)
                except Exception:
                    pass
    
    return sdk_funcs


def generate_report(functions, call_counts, sdk_funcs):
    """Generate a human-readable analysis report."""
    
    # Sort by various criteria
    by_size = sorted(functions, key=lambda f: f['body_lines'], reverse=True)
    by_calls = sorted(call_counts.items(), key=lambda x: x[1], reverse=True)
    
    # Classification summary
    class_counts = defaultdict(int)
    for f in functions:
        class_counts[f['classification']] += 1
    
    report = []
    report.append("=" * 80)
    report.append("   BUMRAD VRAD DLL — DECOMPILED FUNCTION ANALYSIS REPORT")
    report.append("=" * 80)
    report.append("")
    
    report.append(f"Total functions with bodies: {len(functions)}")
    report.append("")
    
    report.append("CLASSIFICATION SUMMARY:")
    report.append("-" * 40)
    for cls, count in sorted(class_counts.items(), key=lambda x: x[1], reverse=True):
        report.append(f"  {cls:<25} {count:>5}")
    report.append("")
    
    report.append("TOP 30 MOST-CALLED FUNCTIONS:")
    report.append("-" * 80)
    for name, count in by_calls[:30]:
        # Find the function info
        func = next((f for f in functions if f['name'] == name), None)
        if func:
            raw = func.get('raw_address', '?')
            cls = func['classification']
            lines = func['body_lines']
            report.append(f"  {name:<25} called {count:>4}x | {lines:>5} lines | {cls}")
        else:
            report.append(f"  {name:<25} called {count:>4}x | (no body found)")
    report.append("")
    
    report.append("TOP 30 LARGEST FUNCTIONS:")
    report.append("-" * 80)
    for f in by_size[:30]:
        report.append(f"  {f['name']:<25} {f['body_lines']:>5} lines | {f['classification']:<20} | raw_addr: {f.get('raw_address', '?')}")
    report.append("")
    
    report.append("FUNCTIONS WITH STRING REFERENCES (likely identifiable):")
    report.append("-" * 80)
    funcs_with_strings = [f for f in functions if len(f['string_refs']) > 0]
    funcs_with_strings.sort(key=lambda f: len(f['string_refs']), reverse=True)
    for f in funcs_with_strings[:50]:
        strs = ', '.join(f['string_refs'][:5])
        report.append(f"  {f['name']:<25} [{len(f['string_refs'])} strings] {strs[:80]}")
    report.append("")
    
    report.append("MATH/GEOMETRY FUNCTIONS (trig, sqrt, float-heavy):")
    report.append("-" * 80)
    math_funcs = [f for f in functions if f['classification'] in ('math_geometry', 'float_heavy')]
    math_funcs.sort(key=lambda f: f['patterns']['trig_ops'] + f['patterns']['sqrt_ops'], reverse=True)
    for f in math_funcs[:30]:
        trig = f['patterns']['trig_ops']
        sqrt = f['patterns']['sqrt_ops']
        report.append(f"  {f['name']:<25} trig:{trig:>3} sqrt:{sqrt:>3} | {f['body_lines']:>5} lines")
    report.append("")
    
    report.append("FILE I/O FUNCTIONS:")
    report.append("-" * 80)
    io_funcs = [f for f in functions if f['classification'] == 'file_io']
    for f in io_funcs:
        report.append(f"  {f['name']:<25} io_ops:{f['patterns']['file_io']:>3} | {f['body_lines']:>5} lines")
    report.append("")
    
    report.append("NAMED SDK FUNCTION REFERENCES (cross-reference candidates):")
    report.append("-" * 80)
    # Find decompiled functions that call SDK-like named functions
    sdk_refs = defaultdict(list)
    for f in functions:
        for named in f.get('named_calls', []):
            if named in sdk_funcs:
                sdk_refs[named].append(f['name'])
    for sdk_name, callers in sorted(sdk_refs.items(), key=lambda x: len(x[1]), reverse=True)[:30]:
        report.append(f"  SDK: {sdk_name:<30} called by {len(callers)} functions")
    
    return '\n'.join(report)


def main():
    print("Parsing decompiled functions...")
    functions = parse_decompiled_functions(DECOMPILED_PATH)
    print(f"Found {len(functions)} functions with bodies")
    
    print("Building call graph...")
    call_counts = build_call_graph(functions)
    
    print("Loading SDK function names...")
    sdk_funcs = find_sdk_function_names(SDK_VRAD_PATH)
    sdk_funcs.update(find_sdk_function_names(SDK_MATHLIB_PATH))
    print(f"Found {len(sdk_funcs)} SDK function names")
    
    print("Generating report...")
    report = generate_report(functions, call_counts, sdk_funcs)
    
    # Write report
    with open(REPORT_PATH, 'w', encoding='utf-8') as f:
        f.write(report)
    print(f"Report written to: {REPORT_PATH}")
    
    # Write JSON catalog
    with open(OUTPUT_PATH, 'w', encoding='utf-8') as f:
        json.dump(functions, f, indent=2, default=str)
    print(f"JSON catalog written to: {OUTPUT_PATH}")
    
    # Print summary to console
    print("\n" + "=" * 60)
    print("QUICK SUMMARY")
    print("=" * 60)
    
    class_counts = defaultdict(int)
    for func in functions:
        class_counts[func['classification']] += 1
    
    for cls, count in sorted(class_counts.items(), key=lambda x: x[1], reverse=True):
        print(f"  {cls:<25} {count:>5}")
    
    print(f"\nTop 10 most-called:")
    for name, count in sorted(call_counts.items(), key=lambda x: x[1], reverse=True)[:10]:
        print(f"  {name:<25} {count:>4} calls")


if __name__ == '__main__':
    main()
