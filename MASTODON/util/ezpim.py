#### This program enables people to write code in EasyRACER (.erc) file
import re
import sys

forbidden_loop_vars = ["r","m"]
binary_op = ['+','-','*','/']
free_reg = []
macros_vars = dict() 
func_attributes = {}
func_ranges = {}
global_program_string = []

def name_check(vars,new_var):
    for exsiting_macros in vars:
        if isinstance(exsiting_macros,int):
            continue
        if new_var in exsiting_macros or exsiting_macros in new_var:
            print(new_var+" conflicts with "+exsiting_macros+", please rename!")
            exit()


def fetch_program(file_addr):
    program_string = []
    comment_block = False
    with open(file_addr, "r") as file:
        for line in file:
            if "/*" in line:
                comment_block = True
            else:
                if comment_block:
                    if "*/" in line:
                        comment_block = False
                else:
                    if not line.isspace() and "//" not in line:
                        program_string.append(line.strip())
    return program_string

def replace_vars(macro_vars, for_vars, for_vals, line):

    start = line.find('[')
    end = line.find(']')

    cnt = 0
    rest_line = line
    complete_line = ""
    while(start != -1):
        complete_line += rest_line[:start]
        tmp = rest_line[start:end+1] # replace only the content inside [...]
        for i in range(len(for_vars)):
            tmp = tmp.replace(for_vars[i], str(for_vals[i]))
        for i in macro_vars:

            tmp = tmp.replace(i, str(macro_vars[i]))
        rest_line = rest_line[end+1:]
        complete_line += tmp
        start = rest_line.find('[')
        end = rest_line.find(']')

        cnt += 1
        if(cnt >10):
            break
    return complete_line + rest_line

def evaluate_line(s):
    res = s
    start = s.find('[')
    end = s.find(']')
    while (start != -1):
        tmp = res[start+1:end]
        res = res.replace("[" + tmp + "]", str(int(eval(tmp))))
        start = res.find('[')
        end = res.find(']')
    return res

def parse_program(start_idx,end_idx,outside_var):
    result = ""
    elseif_list = []
    global_mask = ""

    cnt = start_idx
    depth = 0

    for_vars = []
    for_vals = []
    for_starts = []
    end_conditions = []
    for_incs = []

    while_counter = 0

    while (cnt < end_idx):
        line = global_program_string[cnt]

        if "for" == line[:3]:
            line = replace_vars(outside_var, for_vars, for_vals, line)
            line = evaluate_line(line)
            line = line.replace(' ', '')
            components = re.split(r";", line[4:-1])
            if(len(components) != 3):
                print("ERROR!")
            
            init_ind = components[0].find('=')
            if (components[0][:init_ind] in forbidden_loop_vars):
                print("Sorry, the loop variable ", components[1][:init_ind], "is not allowed... Please choose something else.")
                exit(0)
            pending_for_var = components[0][:init_ind]
            pending_for_val = components[0][init_ind+1:]
            name_check(outside_var,pending_for_var)
            name_check(for_vals,pending_for_var)
            for_vars.append(pending_for_var)
            for_vals.append(int(eval(pending_for_val)))
            cur_end_cond = components[1].replace(pending_for_var, ("for_vals[" + str(depth) + "]"))

            equal_idx = components[2].find('=')
            pending_end_cond = ""
            pending_inc_cond = ""
            if(components[2][equal_idx-1] in binary_op):
                pending_inc_cond = components[2].replace('=','')
            else:
                pending_inc_cond = components[2][equal_idx+1:]
            pending_inc_cond = pending_inc_cond.replace(pending_for_var, ("for_vals[" + str(depth) + "]"))
            pending_end_cond = components[1].replace(pending_for_var,pending_inc_cond)
            if(not eval(cur_end_cond)):
                for_vars.pop()
                for_vals.pop()
                nested_forloops = 0
                cnt += 1
                while(cnt < end_idx):
                    line = global_program_string[cnt]
                    cnt +=1 # the cnt for the next line
                    if "for" == line[:3]:
                        nested_forloops += 1
                    if "endfor" in line:
                        if nested_forloops == 0:
                            break
                        else:
                            nested_forloops -= 1
                continue

            for_starts.append(cnt)
            end_conditions.append(pending_end_cond)
            for_incs.append(pending_inc_cond)
            depth += 1
        elif "endfor" in line:
            if(int(eval(end_conditions[-1]))):

                for_vals[-1] = int(eval(for_incs[-1]))
                cnt = for_starts[-1]
            else:
                # already outof the current loop
                for_vars.pop()
                for_vals.pop()
                for_starts.pop()
                end_conditions.pop()
                for_incs.pop()
                depth -= 1
        elif "if" == line[:2]:
            components = re.split(r";|\(|\)", line)
            ops = components[1].split(" ")
            if (len(ops) < 3):
                print("Parsing error: please add spaces in your if conditionals (it makes parsing easier)")

            tmp = components[0].split(" ")[1].split("<-")[0]
            global_mask = tmp.split(",")[0]
            mask = tmp.split(",")[1]
            elseif_list.append(mask)

            op1 = str(int(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[0])[2:-1])))
            op2 = str(int(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[2]).strip(" [] "))))

            if ops[1] == "<":
                result += "CMPST "
            elif ops[1] == ">":
                result += "CMPLT "
            elif ops[1] == "==":
                result += "CMPEQ "
            result += op1 + " " + op2 + "\n"
            result += "LFLUSH\n"
            result += "GETMASK " +  mask + "\n"
            result += "SETMASK " +  mask + "\n"
        elif "elif" in line:
            result += "UNMASK\n"
            components = re.split(r";|\(|\)", line)
            ops = components[1].split(" ")
            if (len(ops) < 3):
                print("Parsing error: please add spaces in your if conditionals (it makes parsing easier)")

            mask = components[0].split(" ")[1].split("<-")[0]

            op1 = str(int(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[0])[2:-1])))
            op2 = str(int(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[2]))))
            if ops[1] == "<":
                result += "CMPST "
            elif ops[1] == ">":
                result += "CMPLT "
            elif ops[1] == "==":
                result += "CMPEQ "
            result += op1 + " " + op2 + "\n"
            result += "LFLUSH\n"
            result += "GETMASK " +  mask + "\n"
            result += "MOV " + mask + " " + global_mask + "\n"
            for branch in elseif_list:
                result += "DINV " + branch + "\n"
                result += "AND " + global_mask + " " + branch + " " + global_mask + "\n"
                result += "DINV " + branch + "\n"
            result += "SETMASK " +  global_mask + "\n"
            elseif_list.append(mask)
        elif "else" in line:
            result += "UNMASK\n"
            result += "DINV " + elseif_list[0] + "\n"
            result += "MOV " + elseif_list[0] + " " + global_mask + "\n"
            result += "DINV " + elseif_list[0] + "\n"
            for branch in elseif_list[1:]:
                result += "DINV " + branch + "\n"
                result += "AND " + global_mask + " " + branch + " " + global_mask + "\n"
                result += "DINV " + branch + "\n"
            result += "SETMASK " +  global_mask + "\n"
        elif "endif" in line:
            result += "UNMASK\n"
            elseif_list = []
            global_mask = ""
        elif "while" == line[:5]:
            components = re.split(r";|\(|\)", line)

            ops = components[1].split(" ")
            op1 = str(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[0])[2:-1]))
            op2 = str(eval(replace_vars(outside_var, for_vars, for_vals, " " + ops[2])[2:-1]))

            masks = components[0].split(" ")[1].split("<-")[0]
            masks = masks.split(",")
            mask_reg = str(eval(replace_vars(outside_var, for_vars, for_vals, " " + masks[0])[2:-1]))
            mask_throwaway = str(eval(replace_vars(outside_var, for_vars, for_vals, " " + masks[1])[2:-1]))

            comparison = ""
            if (ops[1] == "<"):
                comparison = "CMPST "
            elif (ops[1] == ">"):
                comparison = "CMPLT "
            else:
                print("Error: while loop >= or <= not supported. Please use > or <")
                exit(0)
            
            result += comparison + op1 + " " + op2 + "\n"
            result += "LFLUSH\n"
            result += "GETMASK " + mask_reg + "\n"
            result += ".__while" + str(while_counter) + ":\n"

            result += "GETMASK " + mask_throwaway + "\n"

            result += "SETMASK " + mask_reg + "\n"

        elif "endwhile" == line[:8]:

            result += "UNMASK\n"
            result += comparison + op1 + " " + op2 + "\n"
            result += "LFLUSH\n"
            result += "GETMASK " + mask_reg + "\n"
            result += comparison + op1 + " " + op2 + "\n"
            result += "LFLUSH\n"
            result += "INV_TORUS\n"
            result += "JUMP_COND .__while" + str(while_counter) + "\n"
            result += "GETMASK " + mask_throwaway + "\n"

            while_counter += 1

        elif "#define" in line:
            line = replace_vars(outside_var, for_vars, for_vals, line)
            line = evaluate_line(line)
            # a split function to handle multiple spaces
            components = list(filter(None, line.split(" ")))
            new_macro = components[1]
            if not new_macro in outside_var:
                name_check(outside_var,new_macro)
                macros_vars[new_macro] = int(components[2])
                outside_var[new_macro] = int(components[2])

        elif "func" == line[:4]:
            line = replace_vars(outside_var, for_vars, for_vals, line)
            line = evaluate_line(line)
            components = re.split(r"\(|\)", line[5:])
            func_name = components[0]
            arguments = components[1].split(",")
            arguments_stripped = []
            if components[1] != '':
                for arg in arguments:
                    name_check(outside_var,arg)
                    name_check(for_vals,arg)
                    arguments_stripped.append(arg.strip())
            func_attributes[func_name] = arguments_stripped
            func_start = cnt+1
            found = False
            while(cnt+1 < end_idx):
                cnt += 1
                line = global_program_string[cnt]
                if "endfunc" in line:
                    found = True
                    func_ranges[func_name] = (func_start,cnt)
                    break
                else:
                    continue
            # no endfunc found before the end of file
            if not found:
                print("no endfunc found for "+line)
                exit()
        elif "IF" == line[:2]:
            condition = line[3:-1]
            condition = replace_vars(outside_var,for_vars,for_vals,condition)
            condition = evaluate_line(condition)
            if(condition=="1"):
                cnt += 1
                continue
            else:
                found = False
                while(cnt < end_idx):
                    cnt += 1
                    if(global_program_string[cnt] == "ENDIF"):
                        found = True
                        break
                if not found:
                    print("no ENDIF found for "+line)
                    exit()
        elif "ENDIF" == line:
            cnt += 1
            continue
        else:
            line = replace_vars(outside_var, for_vars, for_vals, line)
            line = evaluate_line(line)

            idx = line.find('(')
            if(idx != -1):
                pending_func_name = line[:idx]
                pending_inputs = line[idx+1:-1]
                for func_name in func_attributes:
                    if func_name == pending_func_name:
                        start_line_cnt = func_ranges[func_name][0]
                        end_line_cnt = func_ranges[func_name][1]

                        param_idx = 0
                        param_values = pending_inputs.split(",")
                        input_vars = {}
                        for param in func_attributes[func_name]:
                            input_vars[param] = "".join(param_values[param_idx].split(" "))
                            param_idx += 1

                        line = parse_program(start_line_cnt,end_line_cnt,{** outside_var,**input_vars})
                        break
            result += line + "\n"
        
        cnt += 1
    return result

def find_largest_smaller_than(S, A):
    # Initialize a variable to store the result
    result = None
    # Iterate through the list of ascending numbers
    for number in S:
        # Check if the current number is smaller than A
        if number < A:
            # Update the result if the current number is the largest so far
            result = number

    return str(result)


def replace_jump_addr(program_string):
    # this will only replace those jump operations
    jump_locations = {}
    line_num = 0
    lines = program_string.split("\n")
    replace_def = []
    for line in lines:
        # if there is a jump routine definition
        if (":" in line):
            jump_name = line.split(":")[0]
            line = line.replace(jump_name, str(line_num + 1))
            if (jump_name in jump_locations):
                jump_locations[jump_name].append(line_num + 1)
            else:
                jump_locations[jump_name] = [line_num + 1]
        line_num += 1 
        replace_def.append(line)

    line_num = 0
    replace_instance = []
    for line in replace_def:
        for jump_name in jump_locations:
            if jump_name in line:
                if ("JUMP_COND" in line):
                    line = line.replace(jump_name, find_largest_smaller_than(jump_locations[jump_name], line_num))
                else:
                    if (len(jump_locations[jump_name]) > 1):
                        print("ERROR: Multiple definition of routine not supported: %s" % (jump_name))
                        exit(-1)
                    line = line.replace(jump_name, str(jump_locations[jump_name][0]))
        line_num += 1
        replace_instance.append(line)

    ret = ""
    for line in replace_instance:
        ret = ret + line + "\n"

    return ret

def delete_trailing_whitespace(program_string):
    lines = program_string.split("\n");
    ret = ""
    for line in lines:
        if line == "\n" or line == "":
            continue
        ret += line.rstrip() + "\n"
    return ret.rstrip()

if __name__ == '__main__':
    file_addr = sys.argv[1]
    input_size = len(sys.argv)
    if input_size > 2:
        if(input_size % 2):
            print("command should have even number of inputs!")
            exit()
        for i in range(2,input_size,2):
            macros_vars[sys.argv[i]] = int(sys.argv[i+1])
    # at this point, mpuNum = 1 by default
    macros_vars["mpuIdx"] = 0
    global_program_string = fetch_program(file_addr)
    total_num_lines = len(global_program_string)
    program_string = parse_program(0,total_num_lines,macros_vars)
    program_string = delete_trailing_whitespace(program_string)
    program_string = replace_jump_addr(program_string)
    if "mpuNum" not in macros_vars:
        # if no mpuNum macro is specified, just output a .rc file with the same name 
        with open(file_addr[:-4] + ".rc", "w") as file:
            # Write a string to the file
            file.write(program_string)
    else:
        with open(file_addr[:-4] + "_0.rc", "w") as file:
            # Write a string to the file
            file.write(program_string)
        for mpuIdx in range(1,macros_vars["mpuNum"]):
            macros_vars["mpuIdx"] = mpuIdx
            program_string = parse_program(0,total_num_lines,macros_vars)
            program_string = delete_trailing_whitespace(program_string)
            program_string = replace_jump_addr(program_string)
            with open(file_addr[:-4] + "_"+str(mpuIdx)+".rc", "w") as file:
            # Write a string to the file
                file.write(program_string)