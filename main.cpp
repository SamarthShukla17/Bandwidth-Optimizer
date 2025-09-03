#include <iostream>
#include <queue>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <string>
#include <sys/stat.h>   // ✅ for file size

using namespace std;

// Helper function to get file size
size_t getFileSize(const string& filename) {
    struct stat stat_buf;
    int rc = stat(filename.c_str(), &stat_buf);
    return rc == 0 ? stat_buf.st_size : 0;
}

struct Node {
    char ch;
    int freq;
    Node *left, *right;
    Node(char c, int f) : ch(c), freq(f), left(nullptr), right(nullptr) {}
    Node(char c, int f, Node* l, Node* r) : ch(c), freq(f), left(l), right(r) {}
};

struct Compare {
    bool operator()(Node* l, Node* r) {
        return l->freq > r->freq;
    }
};

void generateCodes(Node* root, const string& str, unordered_map<char, string>& codes) {
    if (!root) return;
    if (!root->left && !root->right) {
        codes[root->ch] = str;
    }
    generateCodes(root->left, str + "0", codes);
    generateCodes(root->right, str + "1", codes);
}

void freeTree(Node* root) {
    if (!root) return;
    freeTree(root->left);
    freeTree(root->right);
    delete root;
}

void writeFrequencyTable(ofstream& out, const unordered_map<char,int>& freq) {
    size_t mapSize = freq.size();
    out.write(reinterpret_cast<const char*>(&mapSize), sizeof(mapSize));
    for (unordered_map<char,int>::const_iterator it = freq.begin(); it != freq.end(); ++it) {
        char ch = it->first;
        int f = it->second;
        out.write(reinterpret_cast<const char*>(&ch), sizeof(ch));
        out.write(reinterpret_cast<const char*>(&f), sizeof(f));
    }
}

unordered_map<char,int> readFrequencyTable(ifstream& in) {
    unordered_map<char,int> freq;
    size_t mapSize;
    in.read(reinterpret_cast<char*>(&mapSize), sizeof(mapSize));
    for (size_t i = 0; i < mapSize; ++i) {
        char ch;
        int f;
        in.read(reinterpret_cast<char*>(&ch), sizeof(ch));
        in.read(reinterpret_cast<char*>(&f), sizeof(f));
        freq[ch] = f;
    }
    return freq;
}

class BitWriter {
    ofstream& out;
    unsigned char buffer;
    int count;
public:
    BitWriter(ofstream& os) : out(os), buffer(0), count(0) {}
    void writeBit(bool bit) {
        buffer <<= 1;
        if (bit) buffer |= 1;
        count++;
        if (count == 8) {
            out.put(buffer);
            buffer = 0;
            count = 0;
        }
    }
    void writeBits(const string& bits) {
        for (size_t i = 0; i < bits.size(); i++) {
            writeBit(bits[i] == '1');
        }
    }
    void flush() {
        if (count > 0) {
            buffer <<= (8 - count);
            out.put(buffer);
            buffer = 0;
            count = 0;
        }
    }
};

class BitReader {
    ifstream& in;
    unsigned char buffer;
    int count;
public:
    BitReader(ifstream& is) : in(is), buffer(0), count(0) {}
    int readBit() {
        if (count == 0) {
            if (!in.get(reinterpret_cast<char&>(buffer))) return -1;
            count = 8;
        }
        int bit = (buffer >> (count - 1)) & 1;
        count--;
        return bit;
    }
};

Node* buildHuffmanTree(const unordered_map<char,int>& freq) {
    priority_queue<Node*, vector<Node*>, Compare> pq;
    for (unordered_map<char,int>::const_iterator it = freq.begin(); it != freq.end(); ++it) {
        pq.push(new Node(it->first, it->second));
    }
    while (pq.size() > 1) {
        Node* left = pq.top(); pq.pop();
        Node* right = pq.top(); pq.pop();
        Node* parent = new Node('\0', left->freq + right->freq, left, right);
        pq.push(parent);
    }
    return pq.empty() ? nullptr : pq.top();
}

void compress(const string& inputFile, const string& outputFile) {
    ifstream inFile(inputFile, ios::binary);
    if (!inFile) {
        cerr << "Error opening input file.\n";
        return;
    }
    ofstream outFile(outputFile, ios::binary);
    if (!outFile) {
        cerr << "Error opening output file.\n";
        return;
    }

    string data((istreambuf_iterator<char>(inFile)), istreambuf_iterator<char>());

    if(data.empty()) {
        cerr << "Input file is empty.\n";
        return;
    }

    unordered_map<char,int> freq;
    for (size_t i = 0; i < data.size(); i++) freq[data[i]]++;

    writeFrequencyTable(outFile, freq);

    Node* root = buildHuffmanTree(freq);
    unordered_map<char, string> codes;
    generateCodes(root, "", codes);

    BitWriter writer(outFile);
    for (size_t i = 0; i < data.size(); i++) {
        writer.writeBits(codes[data[i]]);
    }
    writer.flush();

    freeTree(root);

    cout << "Compression complete!\n";

    auto originalSize = getFileSize(inputFile);
    auto compressedSize = getFileSize(outputFile);

    cout << "Original file size: " << originalSize << " bytes\n";
    cout << "Compressed file size: " << compressedSize << " bytes\n";

    double ratio = (double)compressedSize / originalSize;
    cout << "Compression ratio: " << ratio << "\n";
    cout << "Space saved: " << ((1 - ratio) * 100) << "%\n";
}

void decompress(const string& inputFile, const string& outputFile) {
    ifstream inFile(inputFile, ios::binary);
    if (!inFile) {
        cerr << "Error opening input file.\n";
        return;
    }
    ofstream outFile(outputFile, ios::binary);
    if (!outFile) {
        cerr << "Error opening output file.\n";
        return;
    }

    unordered_map<char,int> freq = readFrequencyTable(inFile);
    if(freq.empty()) {
        cerr << "Frequency table is empty or corrupted.\n";
        return;
    }

    Node* root = buildHuffmanTree(freq);

    BitReader reader(inFile);
    Node* current = root;
    int bit;
    while ((bit = reader.readBit()) != -1) {
        current = (bit == 0) ? current->left : current->right;
        if (!current->left && !current->right) {
            outFile.put(current->ch);
            current = root;
        }
    }
    freeTree(root);

    cout << "Decompression complete!\n";

    auto decompressedSize = getFileSize(outputFile);
    cout << "Decompressed file size: " << decompressedSize << " bytes\n";
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        cout << "Usage:\n  " << argv[0] << " compress <input file> <output file>\n"
             << "  " << argv[0] << " decompress <input file> <output file>\n";
        return 1;
    }

    string mode = argv[1];
    string input = argv[2];
    string output = argv[3];

    if (mode == "compress") {
        compress(input, output);
    } else if (mode == "decompress") {
        decompress(input, output);
    } else {
        cerr << "Unknown mode '" << mode << "'. Use 'compress' or 'decompress'.\n";
        return 1;
    }
    return 0;
}
