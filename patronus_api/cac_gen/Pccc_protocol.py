import pandas as pd

def generate_pccc_address(logical_address):
    if '/' in logical_address:

        base_address, bit = logical_address.split('/')
        is_bit = True
        bit = int(bit)
    else:

        base_address = logical_address
        is_bit = False
    prefix, suffix = base_address.split(':')
    first_byte = int(prefix[1:])

    second_byte = 0x85
    third_byte = int(suffix)
    fourth_byte = 0x00

    if is_bit:

        mask = 1 << bit
        fifth_byte = mask & 0xFF
        sixth_byte = (mask >> 8) & 0xFF
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X} {fifth_byte:02X} {sixth_byte:02X}"
    else:
        return f"{first_byte:02X} {second_byte:02X} {third_byte:02X} {fourth_byte:02X}"

def process_pccc_addresses(input_file, output_file):

    df = pd.read_excel(input_file)
    results = []
    for logical_address in df.iloc[:, 0]:
        address = generate_pccc_address(logical_address)

        if "/" in logical_address:
            length = 1
        else:
            length = 16

        if "I" in logical_address:
            rw = "R"
        else:
            rw = "R/W"

        results.append([logical_address, address, length, rw])

    result_df = pd.DataFrame(results, columns=["输入字符串", "输出地址", "长度", "R/W"])
    result_df.to_excel(output_file, index=False)
    print(f"处理完成，结果已保存在 {output_file}")


# 调用处理函数
input_file = "input.xlsx"
output_file = "output.xlsx"
process_pccc_addresses(input_file, output_file)
