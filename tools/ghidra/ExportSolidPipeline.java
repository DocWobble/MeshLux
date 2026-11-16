// Export only explicitly selected Make Solid functions; no GUI/app execution.
// @category Reconstruction
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import java.io.*;
import java.nio.file.*;

public class ExportSolidPipeline extends GhidraScript {
    public void run() throws Exception {
        Path out=Paths.get(getScriptArgs()[0]);
        Files.createDirectories(out.resolve("decompiled"));
        DecompInterface d=new DecompInterface();
        d.openProgram(currentProgram);
        try(PrintWriter index=new PrintWriter(Files.newBufferedWriter(out.resolve("status.tsv")));
            PrintWriter calls=new PrintWriter(Files.newBufferedWriter(out.resolve("calls.tsv")))) {
            index.println("address\tcompleted\terror");
            calls.println("caller\tcallee");
            for(String line:Files.readAllLines(out.resolve("targets.txt"))) {
                if(monitor.isCancelled()) break;
                Address a=toAddr(line.trim()); disassemble(a);
                Function f=currentProgram.getFunctionManager().getFunctionAt(a);
                if(f==null)f=createFunction(a,null);
                if(f==null){index.println(a+"\tfalse\tfunction creation failed");continue;}
                DecompileResults r=d.decompileFunction(f,60,monitor);
                index.println(a+"\t"+r.decompileCompleted()+"\t"+r.getErrorMessage().replace('\n',' '));index.flush();
                if(r.decompileCompleted())Files.writeString(out.resolve("decompiled/"+a+".c"),
                    "/* Original executable pseudocode, not recovered source; address "+a+" */\n"+r.getDecompiledFunction().getC());
                for(Function c:f.getCalledFunctions(monitor))calls.println(a+"\t"+c.getEntryPoint());
                calls.flush();
            }
        }finally{d.dispose();}
    }
}
