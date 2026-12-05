#!/usr/bin/env python3
"""Generate 50 owned Java crash fixtures with stack traces and expected methods/opcodes."""
from pathlib import Path
import json
ROOT=Path(__file__).resolve().parent
CASES={
 "NPE":("NullPointerException","invokevirtual","static int run(String s) { return s.length(); } public static void main(String[] a) { run(null); }"),
 "Bounds":("ArrayIndexOutOfBoundsException","iaload","static int run(int[] a) { return a[3]; } public static void main(String[] x) { run(new int[1]); }"),
 "Arithmetic":("ArithmeticException","idiv","static int run(int x) { return 10/x; } public static void main(String[] a) { run(0); }"),
 "Cast":("ClassCastException","checkcast","static String run(Object x) { return (String)x; } public static void main(String[] a) { run(Integer.valueOf(2)); }"),
 "Stack":("StackOverflowError","invokestatic","static int run(int x) { return run(x+1); } public static void main(String[] a) { run(0); }"),
}
def main():
    for folder in ("src","traces","expected"):(ROOT/folder).mkdir(parents=True,exist_ok=True)
    rows=[]
    for kind,(exc,opcode,body) in CASES.items():
        for i in range(10):
            name=f"Crash{kind}{i:02d}"
            (ROOT/"src"/f"{name}.java").write_text(f"public class {name} {{ {body} }}\n",encoding="utf-8")
            (ROOT/"traces"/f"{name}.txt").write_text(f'Exception in thread "main" java.lang.{exc}: fixture {i}\n\\tat {name}.run({name}.java:1)\n\\tat {name}.main({name}.java:1)\n',encoding="utf-8")
            row={"id":name,"exception":f"java.lang.{exc}","expected_method":"run","expected_opcode":opcode,"synthetic":True}
            (ROOT/"expected"/f"{name}.json").write_text(json.dumps(row,sort_keys=True,indent=2)+"\n",encoding="utf-8")
            rows.append(row)
    (ROOT/"MANIFEST.json").write_text(json.dumps({"count":len(rows),"samples":rows},sort_keys=True,indent=2)+"\n",encoding="utf-8")
    print(f"generated {len(rows)} synthetic crash fixtures")
if __name__=="__main__":main()
