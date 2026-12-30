// Ulisses Paixão Cordeiro
// Versão Inicial - Word Level Parallelism

// A classe WLP reúne diferentes técnicas de manipulação
// de bits para obter resultados interessantes em tempo constante

#include <bits/stdc++.h>
#include "WLP.hpp"

using boost::multiprecision::uint128_t; 

using namespace std;

// BlocksLastBitSet: para blocos de tamanho s, é uma palavra com os bits de índices
// 0, s+1, ... , (n-1)(s+2) setados
// Exemplo, para W = 20 e s = 5 é:
// 00001 00001 00001 00001
// (usualmente s = k+1, uma chave de tamanho k + um bit sentinela)
uint128_t WLP::GetBlocksLastBitSet(int s){
    uint128_t R = 0;
    int n = W/s;
    for (int i = 0; i < n; i++){
        R = (R << s) | 1;
    }
    return R;
}

// BlocksFirstBitSet: para blocos de tamanho s, é uma palavra com os bits de índices
// s, 2*s, ... , (n-1)*s setados
// Exemplo, para W = 20 e s = 5 é:
// 10000 10000 10000 10000
// (usualmente s = k+1, uma chave de tamanho k + um bit sentinela)
uint128_t WLP::GetBlocksFirstBitSet(int s){
    uint128_t R = 0;
    int n = W/s;
    for (int i = 0; i < n; i++){
        R = (R << s) | 1;
    }
    R = R << (s-1);
    return R;
}

// Mask: uma máscara de s bits setados como 1
// Exemplo, para s = 5 é:
// 11111
uint128_t WLP::GetBitsMask(int s){
    uint128_t Mask = 0;
    for (int i = 0; i < s; i++)
        Mask = (Mask << 1) | 1;
    return Mask;
}

// P: array contendo as primeiras s potências de 2
// separadas por um bit 0.
// Potências 2^0, 2^1, ... , 2^(s-1)
// (usualmente s = k = (sqrt(w)))
uint128_t WLP::GetPowersOfTwo(int s){
    uint128_t P = 0; 
    for (int i = 0; i < s-1; i++){
        P = (P << s) | 1;
    }
    P = P << (s-2);
    return P;
}

// Input: 
// Uma palavra R de tamanho W com s blocos em que o primeiro bit de cada bloco nos interessa
// Um inteiro s com o número de bits em cada bloco
// Output: Uma palavra que contém apenas os bits de interesse
uint128_t WLP::PerfectSketch(uint128_t R, int s){
    // O multiplicador perfeito "concatena" os s bits de interesse
    // então precisamos espaçá-los no número de bits que não nos interessa, s-1
    uint128_t SketchMultiplier = 0;
    for (int i = 0; i < s; i++){
        SketchMultiplier = (SketchMultiplier << s-1) | 1;
    }
    
    // A palavra apenas com os bits de interesse é de tamanho s+1
    uint128_t SketchMask = GetBitsMask(s);
    
    // Multiplicando, o resultado que queremos estará no bloco mais à direita,
    // como temos s bloco de tamanho s, fazemos um shift a direita de s*s-s
    // Por fim, aplicamos a máscara para obter apenas os bits de interesse
    uint128_t C = (((R * SketchMultiplier) >> s*s-s) & SketchMask);
    
    return C;
}

// Input: 
// Uma palavra X de tamanho W
// O tamanho s dos seus blocos
// Output: Uma palavra de tamanho s com o sumario dos blocos de X
uint128_t WLP::NonEmptyClusters(uint128_t X, int s){
    // F tem apenas os primeiros bits de cada bloco setado
    uint128_t F = GetBlocksFirstBitSet(s);
    
    // Obtemos R_1, que indica com seus bits sentinelas
    // se o primeiro bit de cada bloco está setado
    uint128_t R_1 = X & F;
    
    if (DebugWLP){
        cout << "R_1: ";
        PrintWord(R_1,s);
    }
    
    // Obtemos R_2, que contém os últimos k-1 bits de cada bloco original de X , 
    // mas separados por um bit 0.
    uint128_t R_2 = X ^ R_1;
    
    // Com isso, podemos fazer a comparação paralela de R_2 com F,
    // que nessa perspectiva é composto por várias bitstrings com valor zero
    // intercaladas com 1 para a comparação.
    // O resultado dessa comparação nos diz se cada um dos blocos de R_2 
    // tem valor maior que 0, ou seja, se tem pelo menos um bit 1
    uint128_t R_3 = ParallelComparison(F,R_2,s-1);
            
    // Queremos contudo indicar com um bit 1 os blocos que tem pelo menos
    // um de seus últimos s-1 bits setados, então fazemos um XOR com F 
    R_3 = R_3 ^ F;
    
    if (DebugWLP){
        cout << "R_3: ";
        PrintWord(R_3,s);
    }
    
    // Os bits sentinelas de R_1 indicam se o primeiro bit de cada bloco de X está setado
    // Os bits sentinelas de R_3 indicam se pelo menos um dos últimos s-1 bits de cada bloco X está setado
    // Fazendo R_1 OR R_3 obtemos R informando no bit sentinela se cada bloco de X está vazio ou não
    uint128_t R = R_1 | R_3;
    
    if (DebugWLP){
        cout << "R: ";
        PrintWord(R,s);
    }
    
    // Por fim, fazemos um Sketching para reunir apenas os bits sentinelas.
    // Eles estão separados por s-1 bits desinteressantes, os bits restantes de cada bloco.
    // O resultado C terá tamanho s
    uint128_t C = PerfectSketch(R, s);
    
    if (DebugWLP){
        cout << "C: ";
        PrintWord(C,s);
    }
    return C;
}
    
WLP::WLP(){
    DebugWLP = 2;
}

// Retorna o atual nível de DebugWLP
int WLP::GetDebugLevel(){
    return DebugWLP;
}

// Input: Um inteiro new_debug, pode assumir os valores 0, 1 ou 2
// Muda o nível de DebugWLP para o nível escolhido
// 0: Nenhum DebugWLP
// 1: Debug apenas do MSB
// 2: Debug de todas as operações
void WLP::ChangeDebugLevel(int new_debug){
    if (new_debug == 0 | new_debug == 1 | new_debug == 2)
        DebugWLP = new_debug;
    else
        throw invalid_argument("Nível de DebugWLP só pode ser 0, 1 ou 2");
}

// Retorna o atual tamanho da palavra
int WLP::GetWordSize(){
    return W;
}

// Input: Um inteiro new_w para ser o novo tamanho da palavra
// Alternativamente, se passar um new_s com o tamanho de chave desejado,
// o tamanho da palavra é calculado automaticamente para conter new_s chaves
void WLP::ChangeWordSize(int new_w, int new_s){
    W = new_w;
    if (new_s)
        W = new_s*new_s;
}

// Função auxiliar para converter um uint128 em um bitset de 128 bits
bitset<128> WLP::to_bitset128(const uint128_t& r) {
    uint64_t lo = static_cast<uint64_t>(r);
    uint64_t hi = static_cast<uint64_t>(r >> 64);

    return (std::bitset<128>(hi) << 64) | std::bitset<128>(lo);
}

// Imprime os blocos de uma palavra de tamanho W
// separa os bits em blocos exatos de tamanho s
void WLP::PrintWord128(bitset<128> bits, int s){
    for (int i = W/s*s - 1; i >= 0; i--){
        if (i%s == 0) cout << bits[i] << " ";
        else cout << bits[i];
    }
    cout << endl;
}

void Print128BitSet(bitset<128> bits, int s){
    for (int i = 128 - 1; i >= 0; i--){
        if (i%s == 0) cout << bits[i] << " ";
        else cout << bits[i];
    }
    cout << endl;
}

void WLP::PrintWord(const uint128_t& num, int s){
    PrintWord128(to_bitset128(num),s);
}

// Input: Duas palavras A e B. A contém números a_0, ... , a_n 
// e cada número tem s bits. Entre cada número há um bit 0 de espaço.
// O mesmo vale para B, com b_0, ... , b_n.
// Output: Uma palavra R com o resultado de a_i >= b_i nos bits que 
// ocupavam o espaço entre cada número nos arrays de input
uint128_t WLP::ParallelComparison(uint128_t A, uint128_t B, int s){
    if (DebugWLP > 1)
        cout << "\nCOMPARAÇÃO PARALELA\n";

    // Pegamos uma palavra que tem o primeiro bit de cada bloco setado
    // O tamanho de um bloco eh o tamanho das chaves + o bit sentinela 
    uint128_t BlocksFirstBitSet = GetBlocksFirstBitSet(s+1);
    
    // Setamos os bits de espaço de A como 1.
    uint128_t newA = A | BlocksFirstBitSet;
    
    
    if (DebugWLP > 1){
        cout << "A: ";
        PrintWord(newA,s+1);
        cout << "B: ";
        PrintWord(B,s+1);
        string line(W+s+2, '-');
        cout << line << "\n";
    }
    // Fazemos a subtração de A por B, obtendo em cada bit sentinela
    // o resultado de a_i >= b_i. 
    // Aplicamos uma máscara para que os outros bits sejam zerados.
    uint128_t R = (newA - B) & BlocksFirstBitSet;
    
    if (DebugWLP > 1){
        cout << "R: ";
        PrintWord(R,s+1);
    }
    
    return R;
}

// Input: Uma chave q de tamanho s
// Output: Uma palavra Q de tamanho W em que q se repete n vezes,
// onde n = W/(s+1), com as repetições interespaçados por um bit 1.
uint128_t WLP::ParallelTile(uint128_t q, int s){
    if (DebugWLP > 1)
        cout << "\nPARALLEL TILE\n";

    uint128_t BlocksFirstBitSet = GetBlocksFirstBitSet(s+1);
   
    if (DebugWLP > 1){
        cout << "M: ";
        PrintWord(BlocksFirstBitSet,s+1);
    }

    uint128_t BlocksLastBitSet = GetBlocksLastBitSet(s+1);
    
    uint128_t Q = q * BlocksLastBitSet | BlocksFirstBitSet;

    if (DebugWLP > 1){
        cout << "Q: ";
        PrintWord(Q,s+1);
    }
    return Q;
}

// Input: Uma palavra R com W/(s+1) bits de interesse separados por s bits 0.
// Output: A soma dos bits de interesse.
// Exemplo: R = a0000 b0000 c0000 d0000
//          Sum = a + b + c + d
int WLP::ParallelSum(uint128_t R, int s){
    if (DebugWLP > 1)
        cout << "\nSOMA PARALELA\n";

    uint128_t BlocksLastBitSet = GetBlocksLastBitSet(s+1);

    if (DebugWLP > 1){
        cout << "M: ";
        PrintWord(BlocksLastBitSet,s+1);
    }

    int NumBlocks = W/(s+1);

    // Precisamos de uma máscara que comporte uma soma que tem como seu valor máximo NumBlocks.
    // lg(NumBlocks) nos dá o expoente da potência de 2 que precisamos, somamos 1 pois o índice começa em 0. 
    // Assim, ceil(lg(NumBlocks+1)) nos dá exatamente o número de bits 1 que queremos na máscara. 
    uint128_t SumMask = GetBitsMask(ceil(log2(NumBlocks+1)));
    
    // Multiplicamos R pelo multiplicador adequado que "sobrepõe" os
    // bits de interesse, os somando nos índices dos últimos bits da palavra.
    // Fazemos então um shift no número de bits até esses últimos bits, obtidos com o número de blocos.
    // Com isso, levamos os bits para direita e por fim aplicamos uma máscara para obter apenas eles.
    int sum = static_cast<int64_t>(((R * BlocksLastBitSet) >> NumBlocks*(s+1)-1) & SumMask);
    
    if (DebugWLP > 1)
        cout << "Sum: " << sum << "\n";
    
    return sum;
}

// Input:
// Um array de inteiros X = x1 , ... , xn de s bits ordenados (x1 < x2 < ... < xn),
// reunidos numa palavra com um bit de espaço entre eles.
// Uma query q tambem de tamanho s.
// Um inteiro s, o tamanho das chaves e da query.
// Output: O número de elementos no array que é menor ou igual a q.
int WLP::ParallelRank(uint128_t X, uint128_t q, int s){
    if (DebugWLP > 1)
        cout << "\nRANK PARALELO\n";

    // Transformamos a query q de tamanho s em uma palavra de tamanho W
    uint128_t Q = ParallelTile(q,s);
    
    // Comparamos Q com as chaves de X
    uint128_t R = ParallelComparison(Q,X,s);
    
    // Somamos os bits significativos de R, 
    // obtendo o rank de q em relação às chaves de X
    int rank = ParallelSum(R,s);
    
    if (DebugWLP > 1)
        cout << "Rank: " << rank << "\n";
    
    return rank;
}

// Input: Uma palavra X de tamanho W, sendo W um quadrado perfeito
// Output: O índice do bit 1 mais a esquerda em X
int WLP::MostSignificantBit(uint128_t X){
    if (DebugWLP)
        cout << "\nBIT MAIS SIGNIFICATIVO\n";

    if (X == 0){
        if (DebugWLP)
        cout << "Não há bits ligados nessa palavra" << "\n"; 
        return -1;
    }

    // Dividiremos X em clusters de tamanho sqrt(W)
    // então agora vamos passar a usar s = sqrt(W).
    // Por isso, W precisa ser um quadrado perfeito.
    int s = sqrt(W);
    
    // Identificar os clusters não-vazios
    uint128_t C = NonEmptyClusters(X,s);
    
    // Encontrar o indice c do primeiro bloco não vazio
    // A ideia: P contém as primeiras s potências de 2.
    // Queremos fazer o rank de C com P e assim descobrir qual o número 
    // de potências menores ou iguais a C, o que nos dá o índice do seu
    // primeiro bit setado, c.
    int c;
    // Problema: Cada potência ocupa s bits e precisamos espaçá-las
    // por um bit. O tamanho da palavra será W + sqrt(W), passando do limite.
    // A solução: Fazemos um caso especial separado para o primeiro bit de C,
    // ou seja para a última potência de 2 a ser usada, 2^s.
    // P então tem apenas as potências 2^0, 2^1, ... , 2^(s-1)
    uint128_t P = GetPowersOfTwo(s);
    
    if (DebugWLP){
        cout << "P: ";
        PrintWord(P,s+1);
    }
    
    // Caso especial
    uint128_t FirstPower = (1 << s-1); // 2^s
    if (C & FirstPower) 
        c = s - 1;
    else 
        c = ParallelRank(P,C,s) - 1;
    
    if (DebugWLP)
        cout << "c: " << c << "\n";
    
    // Encontrar o indice d do primeiro bit 1 no cluster
    // Pegamos o cluster X_c fazendo um shift em c*k para a direita
    // Assim, os bits do cluster que queremos são apenas os s bits mais à direita
    // Aplicamos então uma máscara de tamanho s para capturar apenas eles
    uint128_t ClusterMask = GetBitsMask(s); // mascara de tamanho s = sqrt(W), tamanho de um cluster
    uint128_t X_c = ((X >> (c*s)) & ClusterMask); // cluster c de X
    
    if (DebugWLP){
        cout << "X_c: ";
        PrintWord(X_c,s);
    }
    
    // Novamente temos a questão do tamanho das potências de 2, 
    // então aplicamos o caso especial 
    int d;
    if (X_c & FirstPower)
        d = s - 1;
    else
        d = ParallelRank(P,X_c,s) - 1;
    
    if (DebugWLP)
        cout << "MSB(X_c): " << d << "\n";
    
        // O bit mais signifcativo de x é dado por c*sqrt(w) + d
    int MSB = c * s + d;
    
    if (DebugWLP)
        cout << "MSB(X): " << MSB << "\n";

    return MSB;
}

// Input: Duas palavras A e B de tamanho W
// Output: O tamanho do maior prefixo comum de A e B
// Exemplo: A = 0101110011011001
//          B = 0101110010001011
//              =========|     
//  LCP(A,B) = 9
int WLP::LCP(uint128_t A, uint128_t B){
    if (DebugWLP){
        cout << "LCP\n";
        cout << "A: ";
        PrintWord(A,sqrt(W));
        cout << "B: ";
        PrintWord(B,sqrt(W));
    }
    // Primeiro calculamos C = A XOR B
    uint128_t C = A ^ B;
    if (DebugWLP){
        cout << "C: ";
        PrintWord(C,sqrt(W));
    }

    ChangeDebugLevel(0);
    // C terá seus bits mais a esquerda todos zerados sequencialmente
    // até chegar em um bit 1, o primeiro bit que difere A e B
    // Exemplo: A = 0101110011011001
    //          B = 0101110010001011
    //          C = 0000000001   

    // Calcular o MSB(C) portanto nos dá o índice do primeiro bit que difere A e B
    // Para obter o LCP(A,B), basta então tirar esse índice do número de bits das palavras, W
    int lcp = W - 1 - MostSignificantBit(C);

    ChangeDebugLevel(1);

    if (DebugWLP)
        cout << "LCP(A,B) = " << lcp << "\n";

    return lcp;
}
