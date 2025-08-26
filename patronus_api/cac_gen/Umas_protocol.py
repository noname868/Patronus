import pandas as pd
def generate_umas_address(logical_address):
    # 处理I、IW线圈的情况
    if logical_address.startswith('IW'):
        first_byte = 0x81  # IW线圈的第一个字节为81
        pre_dot, post_dot = logical_address[2:].split('.')  # 跳过IW
        pre_dot_value = int(pre_dot)  # 小数点前的数字
        post_dot_value = int(post_dot)  # 小数点后的数字
        second_byte = pre_dot_value & 0xFF
        third_byte = (pre_dot_value >> 8) & 0xFF
        fourth_byte = post_dot_value
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

    elif logical_address.startswith('I'):
        first_byte = 0x81  # I线圈的第一个字节为81
        pre_dot, post_dot = logical_address[1:].split('.')  # 跳过I
        pre_dot_value = int(pre_dot)
        post_dot_value = int(post_dot)
        second_byte = pre_dot_value & 0xFF
        third_byte = (pre_dot_value >> 8) & 0xFF
        fourth_byte = post_dot_value
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

    elif logical_address.startswith('QW'):
        first_byte = 0x82  # QW线圈的第一个字节为82
        pre_dot, post_dot = logical_address[2:].split('.')  # 跳过QW
        pre_dot_value = int(pre_dot)
        post_dot_value = int(post_dot)
        second_byte = pre_dot_value & 0xFF
        third_byte = (pre_dot_value >> 8) & 0xFF
        fourth_byte = post_dot_value
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

    elif logical_address.startswith('Q'):
        first_byte = 0x82  # Q线圈的第一个字节为82
        pre_dot, post_dot = logical_address[1:].split('.')  # 跳过Q
        pre_dot_value = int(pre_dot)
        post_dot_value = int(post_dot)
        second_byte = pre_dot_value & 0xFF
        third_byte = (pre_dot_value >> 8) & 0xFF
        fourth_byte = post_dot_value
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

    elif logical_address.startswith('M'):
        if logical_address.startswith('MW'):
            first_byte = 0x02
            second_byte = 0x03
            address_value = int(logical_address[2:])  # 提取MW之后的数字
        elif logical_address.startswith('MF'):
            first_byte = 0x02
            second_byte = 0x03
            address_value = int(logical_address[2:])  # 提取MF之后的数字
            third_byte = address_value & 0xFF
            fourth_byte = (address_value >> 8) & 0xFF
            first_result = f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"
            address_value += 1
            third_byte = address_value & 0xFF
            fourth_byte = (address_value >> 8) & 0xFF
            second_result = f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"
            return first_result + " 和 " + second_result
        else:
            first_byte = 0x02
            second_byte = 0x02
            address_value = int(logical_address[1:])  # 提取M之后的数字

        third_byte = address_value & 0xFF
        fourth_byte = (address_value >> 8) & 0xFF
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

    else:
        return "Invalid address format"


# 读取Excel文件并处理
def process_addresses(input_file, output_file):
    # 读取输入的Excel表格
    df = pd.read_excel(input_file)

    # 假设输入地址在第一列
    results = []
    for logical_address in df.iloc[:, 0]:
        address = generate_umas_address(logical_address)  # 生成四个字节地址

        # 根据规则生成长度
        if "W" in logical_address:
            length = 16
        elif "F" in logical_address:
            length = 32
        else:
            length = 1

        # 根据规则生成R/W
        if "I" in logical_address:
            rw = "R"
        else:
            rw = "R/W"

        results.append([logical_address, address, length, rw])

    # 将结果写入新的Excel文件
    result_df = pd.DataFrame(results, columns=["输入字符串", "四个字节地址", "长度", "R/W"])
    result_df.to_excel(output_file, index=False)
    print(f"处理完成，结果保存在 {output_file}")


# 调用处理函数
input_file = "input.xlsx"
output_file = "output.xlsx"
process_addresses(input_file, output_file)
