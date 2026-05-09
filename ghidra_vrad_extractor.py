# GHIDRA PYTHON SCRIPT FOR VRAD FUNCTION EXTRACTION
# Save as: find_vrad_functions.py
# Run in Ghidra Script Manager via Window → Script Manager

from ghidra.program.model.address import AddressSet
import json

def find_functions_by_call_count():
    """Find most frequently called functions"""
    fm = currentProgram.getFunctionManager()
    call_counts = {}
    
    for func in fm.getFunctions(True):
        # Count who calls this function
        refs = getReferencesTo(func.getEntryPoint())
        call_count = 0
        for ref in refs:
            if ref.getReferenceType().isCall():
                call_count += 1
        call_counts[func.getName()] = call_count
    
    # Sort by frequency
    sorted_funcs = sorted(call_counts.items(), key=lambda x: x[1], reverse=True)
    
    print("\n=== MOST FREQUENTLY CALLED FUNCTIONS ===\n")
    for name, count in sorted_funcs[:50]:
        if count > 5:  # Only show frequently called
            print(f"{name:<40} called {count:>4} times")


def extract_function_details(func_name):
    """Extract detailed info about a specific function"""
    fm = currentProgram.getFunctionManager()
    
    # Find the function
    symbols = currentProgram.getSymbolTable().getSymbols(func_name)
    if not symbols:
        print(f"Function {func_name} not found")
        return
    
    func = fm.getFunctionContaining(symbols[0].getAddress())
    
    if func is None:
        print(f"Function {func_name} not found")
        return
    
    print(f"\n=== FUNCTION: {func_name} ===")
    print(f"Address: {func.getEntryPoint()}")
    print(f"Size: {func.getBody().getNumAddresses()} bytes")
    print(f"Parameters: {func.getSignature()}")
    
    print("\nCALLS TO:")
    for ref_func in func.getCalledFunctions(None):
        print(f"  - {ref_func.getName()}")
    
    print("\nCALLED FROM:")
    refs = getReferencesTo(func.getEntryPoint())
    caller_count = 0
    for ref in refs:
        if ref.getReferenceType().isCall():
            from_func = getFunctionContaining(ref.getFromAddress())
            if from_func:
                print(f"  - {from_func.getName()}")
                caller_count += 1
                if caller_count > 10:
                    print(f"  ... and {len([r for r in refs if r.getReferenceType().isCall()]) - 10} more")
                    break


def list_float_heavy_functions():
    """Find functions that use float operations (likely graphics/math)"""
    fm = currentProgram.getFunctionManager()
    float_funcs = []
    
    for func in fm.getFunctions(True):
        # Check if function signature contains float or double
        sig = func.getSignature()
        if 'float' in sig or 'double' in sig:
            float_funcs.append((func.getName(), func.getEntryPoint()))
    
    print(f"\nFound {len(float_funcs)} functions with float parameters")
    for name, addr in sorted(float_funcs)[:30]:
        print(f"  {name:<40} @ {addr}")


def export_all_functions_to_json():
    """Export all functions to JSON format"""
    fm = currentProgram.getFunctionManager()
    functions_data = []
    
    for func in fm.getFunctions(True):
        func_info = {
            'name': str(func.getName()),
            'address': str(func.getEntryPoint()),
            'size': func.getBody().getNumAddresses(),
            'external': func.isExternal(),
            'called_functions': [],
            'called_by_count': 0
        }
        
        # Get all called functions
        for ref_func in func.getCalledFunctions(None):
            func_info['called_functions'].append(str(ref_func.getName()))
        
        # Count callers
        refs = getReferencesTo(func.getEntryPoint())
        for ref in refs:
            if ref.getReferenceType().isCall():
                func_info['called_by_count'] += 1
        
        functions_data.append(func_info)
    
    # Save to file in /tmp
    import json as json_module
    with open('/tmp/vrad_functions.json', 'w') as f:
        json_module.dump(functions_data, f, indent=2)
    
    print(f"\nExported {len(functions_data)} functions to /tmp/vrad_functions.json")


# Run analysis
print("Analyzing VRAD binary...")
print("=" * 80)
find_functions_by_call_count()
print("\n" + "=" * 80)
extract_function_details("FUN_00012170")  # The most called function
print("\n" + "=" * 80)
list_float_heavy_functions()
print("\n" + "=" * 80)
export_all_functions_to_json()

print("\nDone!")