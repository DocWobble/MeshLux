// Export address-indexed functions and decompile functions referring to mesh I/O diagnostics.
// @category Reconstruction
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

public class ExportReconstruction extends GhidraScript {
    public void run() throws Exception {
        Path out = Paths.get(getScriptArgs()[0]);
        Files.createDirectories(out.resolve("decompiled"));
        Set<Function> selected = new TreeSet<>((a,b) -> a.getEntryPoint().compareTo(b.getEntryPoint()));
        if (getScriptArgs().length > 1) {
            for (String line : Files.readAllLines(Paths.get(getScriptArgs()[1]))) {
                Address a = toAddr(line.trim());
                disassemble(a);
                Function f = currentProgram.getFunctionManager().getFunctionAt(a);
                if (f == null) f = createFunction(a, null);
                if (f != null) selected.add(f);
            }
        }
        try (PrintWriter w = new PrintWriter(Files.newBufferedWriter(out.resolve("functions.tsv")))) {
            w.println("address\tname\tsize\tsignature");
            FunctionIterator fs = currentProgram.getFunctionManager().getFunctions(true);
            while (fs.hasNext() && !monitor.isCancelled()) {
                Function f = fs.next();
                w.println(f.getEntryPoint()+"\t"+f.getName(true)+"\t"+f.getBody().getNumAddresses()+"\t"+f.getSignature());
                if (f.getName().equals("entry")) selected.add(f);
            }
        }
        try (PrintWriter w = new PrintWriter(Files.newBufferedWriter(out.resolve("io-string-xrefs.tsv")))) {
            w.println("string_address\tstring\tref_address\tfunction_address\tfunction_name");
            DataIterator ds = currentProgram.getListing().getDefinedData(true);
            while (ds.hasNext() && !monitor.isCancelled()) {
                Data d = ds.next();
                if (!d.hasStringValue()) continue;
                String s = String.valueOf(d.getValue());
                if (!(s.contains("MeshIO") || s.contains("Read_STL") || s.contains("Read_OBJ") || s.contains("MeshIO.cpp") || s.contains("Write_OBJ"))) continue;
                ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(d.getAddress());
                while (refs.hasNext()) {
                    Reference r = refs.next();
                    Function f = currentProgram.getFunctionManager().getFunctionContaining(r.getFromAddress());
                    w.println(d.getAddress()+"\t"+s.replace('\n',' ').replace('\t',' ')+"\t"+r.getFromAddress()+"\t"+(f==null?"":f.getEntryPoint())+"\t"+(f==null?"":f.getName(true)));
                    if (f!=null) selected.add(f);
                }
            }
        }
        // Seed mesh container and I/O virtual methods using independently parsed RTTI.
        Path vftables = out.getParent().resolve("vftables.tsv");
        if (Files.exists(vftables)) {
            for (String line : Files.readAllLines(vftables)) {
                String[] cols = line.split("\\t");
                if (cols.length < 5) continue;
                if (!(cols[0].equals(".?AVMeshIO@rms@@") || cols[0].equals(".?AVVFTriangleMesh@rms@@") || cols[0].equals(".?AVGSurface@rms@@"))) continue;
                Address addr = toAddr(cols[4]);
                Function f = currentProgram.getFunctionManager().getFunctionAt(addr);
                if (f != null) selected.add(f);
            }
        }
        try (PrintWriter edges = new PrintWriter(Files.newBufferedWriter(out.resolve("selected-call-edges.tsv")))) {
            edges.println("caller_address\tcaller_name\tcallee_address\tcallee_name");
            for (Function f : selected) {
                for (Function c : f.getCalledFunctions(monitor))
                    edges.println(f.getEntryPoint()+"\t"+f.getName(true)+"\t"+c.getEntryPoint()+"\t"+c.getName(true));
                for (Function c : f.getCallingFunctions(monitor))
                    edges.println(c.getEntryPoint()+"\t"+c.getName(true)+"\t"+f.getEntryPoint()+"\t"+f.getName(true));
            }
        }
        Function crash = currentProgram.getFunctionManager().getFunctionContaining(toAddr("1405ba3bd"));
        if (crash != null) selected.add(crash);
        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);
        try (PrintWriter index = new PrintWriter(Files.newBufferedWriter(out.resolve("decompile-status.tsv")))) {
            index.println("address\tname\tcompleted\terror");
            for (Function f : selected) {
                if (monitor.isCancelled()) break;
                DecompileResults result = decomp.decompileFunction(f, 120, monitor);
                index.println(f.getEntryPoint()+"\t"+f.getName(true)+"\t"+result.decompileCompleted()+"\t"+result.getErrorMessage().replace('\n',' '));
                if (result.decompileCompleted()) {
                    String header = "/* Ghidra pseudocode, not original source.\nInput SHA256: 73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b\nAddress: "+f.getEntryPoint()+"\nFunction: "+f.getName(true)+" */\n";
                    Files.writeString(out.resolve("decompiled/"+f.getEntryPoint()+".c"), header+result.getDecompiledFunction().getC(), StandardCharsets.UTF_8);
                }
            }
        } finally { decomp.dispose(); }
        println("Reconstruction export completed: "+out);
    }
}
