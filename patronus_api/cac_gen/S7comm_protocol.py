import pandas as pd
import re

def generate_bytes(input_str):

    first_two_bytes = [0x00, 0x00]

    area_map = {
        'I': 0x81,
        'Q': 0x82,
        'M': 0x83,
        'DB': 0x84,
        'DI': 0x85,
        'L': 0x85,
        'V': 0x87,
        'C': 0x1C,
        'T': 0x1D
    }


    if input_str.startswith("DB"):
        area = "DB"
        address_str = input_str[2:]
        db_number = int(address_str.split('.')[0])
        first_two_bytes = [(db_number >> 8) & 0xFF, db_number & 0xFF]

        match = re.search(r'\.(?:DBX|DBD|DBW|DBB)(\d+)(?:\.(\d+))?', address_str)
        if match:
            address_str = match.group(1)
            decimal_part = match.group(2)
            if decimal_part:
                address_str += '.' + decimal_part
            else:
                address_str += '.0'
        else:
            address_str = address_str.split('.', 1)[1] if '.' in address_str else address_str
    else:
        match = re.match(r'([A-Z]{1,2})(\d+)(?:\.(\d+))?', input_str)
        if match:
            area = input_str[0]
            address_str = match.group(2)
            decimal_part = match.group(3) if match.group(3) else '0'
            address_str += '.' + decimal_part

    third_byte = area_map.get(area, 0x00)

    if '.' in address_str:
        address_part = address_str.split('.')
        byte_addr = int(address_part[0])
        bit_addr = int(address_part[1]) if len(address_part) > 1 else 0
    else:
        byte_addr = int(address_str)
        bit_addr = 0

    byte_addr = (byte_addr << 3) + bit_addr
    last_three_bytes = [
        (byte_addr >> 16) & 0xFF,
        (byte_addr >> 8) & 0xFF,
        byte_addr & 0xFF
    ]
    result = first_two_bytes + [third_byte] + last_three_bytes
    return result


def calculate_length(input_str):
    if input_str.startswith("DB"):
        match = re.search(r'DB\d+\.(?:DB)([DBBWX])', input_str)
        if match:
            letter = match.group(1)
            if letter == 'D':
                return 32
            elif letter == 'B':
                return 8
            elif letter == 'X':
                return 1
            elif letter == 'W':
                return 16
    else:

        match = re.match(r'([A-Z]{1,2})(\d+)', input_str)
        if match:
            area = match.group(1)
            if area[-1] == 'D':
                return 32
            elif area[-1] == 'B':
                return 8
            elif area[-1] == 'W':
                return 16
            elif area[-1] in ['X', None]:
                return 1

    return 1


def determine_rw(input_str):
    if input_str.startswith("I"):
        return "R"
    else:
        return "R/W"


def process_excel(input_file, output_file):
    df = pd.read_excel(input_file)

    results = df.iloc[:, 0].apply(lambda x: [x] + generate_bytes(x) + [calculate_length(x), determine_rw(x)])

    results_df = pd.DataFrame(results.tolist(), columns=['输入信息', '地址_1', '地址_2', '地址_3', '地址_4', '地址_5', '地址_6', '长度', 'RW'])

    for col in ['地址_1', '地址_2', '地址_3', '地址_4', '地址_5', '地址_6']:
        results_df[col] = results_df[col].apply(lambda x: f"{x:02X}")
    results_df['地址'] = results_df[['地址_1', '地址_2', '地址_3', '地址_4', '地址_5', '地址_6']].apply(lambda x: ' '.join(x), axis=1)

    results_df = results_df[['输入信息', '地址', '长度', 'RW']]
    results_df.to_excel(output_file, index=False)
    print(f"处理完成，结果已保存到 {output_file}")


input_file = 'input.xlsx'
output_file = 'output.xlsx'
process_excel(input_file, output_file)
