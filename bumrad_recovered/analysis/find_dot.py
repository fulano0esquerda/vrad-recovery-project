import json
import os

catalog_path = r"d:\Personal\Code\bumrad_recovery_project\bumrad_recovered\analysis\function_catalog.json"
if os.path.exists(catalog_path):
    with open(catalog_path, 'r') as f:
        data = json.load(f)
    
    # Filter for functions with dot products or trig
    sorted_dot = sorted(data, key=lambda x: x['patterns'].get('dot_products', 0), reverse=True)
    
    print("TOP 10 FUNCTIONS BY DOT PRODUCT COUNT:")
    for f in sorted_dot[:10]:
        print(f"{f['name']}: {f['patterns']['dot_products']} dot products, {f['body_lines']} lines")
    
    print("\nFUNCTIONS CALLED AROUND 338 TIMES (if any):")
    # Note: the catalog doesn't have call counts, the report does.
    # But I can check if any FUN_10012170 exists in the name list.
    found_12170 = [f for f in data if "12170" in f['name']]
    if found_12170:
        print(f"Found match for 12170: {found_12170[0]['name']}")
    else:
        print("12170 not found by name.")
