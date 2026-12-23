#include "pch.h"
#include "CustomMaterialDefinitions.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <unordered_set>

namespace {
    enum class TokenKind {
        End,
        Text,
        ObjectOpen,
        ObjectClose,
        ArrayOpen,
        ArrayClose,
        Colon,
        Comma,
        Invalid
    };

    struct Token {
        TokenKind kind = TokenKind::End;
        std::string text;
        size_t offset = 0;
    };

    class Tokenizer {
    public:
        explicit Tokenizer( std::string_view source ) : m_Source( source ) {}

        Token Next() {
            SkipTrivia();
            Token token;
            token.offset = m_Position;
            if ( m_Position >= m_Source.size() ) return token;

            const char ch = m_Source[m_Position++];
            switch ( ch ) {
            case '{': token.kind = TokenKind::ObjectOpen; return token;
            case '}': token.kind = TokenKind::ObjectClose; return token;
            case '[': token.kind = TokenKind::ArrayOpen; return token;
            case ']': token.kind = TokenKind::ArrayClose; return token;
            case ':': token.kind = TokenKind::Colon; return token;
            case ',': token.kind = TokenKind::Comma; return token;
            case '"':
            case '\'':
                token.kind = TokenKind::Text;
                return ReadQuoted( ch, token );
            default:
                --m_Position;
                return ReadBareWord();
            }
        }

    private:
        void SkipTrivia() {
            for ( ;; ) {
                while ( m_Position < m_Source.size() && std::isspace( static_cast<unsigned char>(m_Source[m_Position]) ) )
                    ++m_Position;

                if ( m_Position + 1 >= m_Source.size() || m_Source[m_Position] != '/' ) return;
                const char next = m_Source[m_Position + 1];
                if ( next == '/' ) {
                    m_Position += 2;
                    while ( m_Position < m_Source.size() && m_Source[m_Position] != '\n' ) ++m_Position;
                } else if ( next == '*' ) {
                    m_Position += 2;
                    while ( m_Position + 1 < m_Source.size() &&
                        !( m_Source[m_Position] == '*' && m_Source[m_Position + 1] == '/' ) ) ++m_Position;
                    if ( m_Position + 1 < m_Source.size() ) m_Position += 2;
                } else {
                    return;
                }
            }
        }

        Token ReadQuoted( char quote, Token token ) {
            while ( m_Position < m_Source.size() ) {
                char ch = m_Source[m_Position++];
                if ( ch == quote ) return token;
                if ( ch != '\\' ) {
                    token.text.push_back( ch );
                    continue;
                }
                if ( m_Position >= m_Source.size() ) break;
                ch = m_Source[m_Position++];
                switch ( ch ) {
                case 'n': token.text.push_back( '\n' ); break;
                case 'r': token.text.push_back( '\r' ); break;
                case 't': token.text.push_back( '\t' ); break;
                default: token.text.push_back( ch ); break;
                }
            }
            token.kind = TokenKind::Invalid;
            return token;
        }

        Token ReadBareWord() {
            Token token;
            token.kind = TokenKind::Text;
            token.offset = m_Position;
            while ( m_Position < m_Source.size() ) {
                const char ch = m_Source[m_Position];
                if ( std::isspace( static_cast<unsigned char>(ch) ) || ch == '{' || ch == '}' ||
                    ch == '[' || ch == ']' || ch == ':' || ch == ',' ) break;
                if ( ch == '/' && m_Position + 1 < m_Source.size() &&
                    ( m_Source[m_Position + 1] == '/' || m_Source[m_Position + 1] == '*' ) ) break;
                token.text.push_back( ch );
                ++m_Position;
            }
            if ( token.text.empty() ) token.kind = TokenKind::Invalid;
            return token;
        }

        std::string_view m_Source;
        size_t m_Position = 0;
    };

    class Parser {
    public:
        explicit Parser( std::string_view source ) : m_Tokenizer( source ) { m_Token = m_Tokenizer.Next(); }

        bool Parse( std::vector<CustomMaterialDefinition>& definitions ) {
            if ( !Expect( TokenKind::ObjectOpen, "expected a top-level object" ) ) return false;
            bool foundMaterials = false;
            while ( m_Token.kind != TokenKind::ObjectClose ) {
                if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in top-level object" );
                std::string key;
                if ( !ReadText( key, "expected a property name" ) || !Expect( TokenKind::Colon, "expected ':' after property name" ) )
                    return false;

                if ( NormalizeCustomMaterialName( key ) == "materials" ) {
                    if ( foundMaterials ) return Fail( "duplicate 'materials' property" );
                    foundMaterials = true;
                    if ( !ParseMaterials( definitions ) ) return false;
                } else if ( !SkipValue() ) {
                    return false;
                }
                AcceptComma();
            }
            Advance();
            if ( m_Token.kind != TokenKind::End ) return Fail( "unexpected data after top-level object" );
            if ( !foundMaterials ) return Fail( "missing 'materials' array" );
            return true;
        }

        const std::string& Error() const { return m_Error; }

    private:
        bool ParseMaterials( std::vector<CustomMaterialDefinition>& definitions ) {
            if ( !Expect( TokenKind::ArrayOpen, "expected 'materials' to be an array" ) ) return false;
            std::unordered_set<std::string> names;
            while ( m_Token.kind != TokenKind::ArrayClose ) {
                if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in materials array" );
                CustomMaterialDefinition definition;
                if ( !ParseMaterial( definition ) ) return false;
                if ( definition.name.empty() ) return Fail( "material is missing 'name'" );
                if ( !names.insert( NormalizeCustomMaterialName( definition.name ) ).second )
                    return Fail( "duplicate material name '" + definition.name + "'" );
                if ( definition.pixelShader.empty() ) return Fail( "material '" + definition.name + "' is missing 'ps'" );
                if ( definition.DE_Scene && !definition.vertexShader.empty() )
                    return Fail( "scene material '" + definition.name + "' must use the original vertex shader" );
                if ( definition.textures.size() > 10 )
                    return Fail( "material '" + definition.name + "' uses more than 10 custom textures (slots t32-t41)" );
                if ( definition.pixelShaderParameters.size() > 16384 )
                    return Fail( "material '" + definition.name + "' has too many pixel-shader parameters" );
                definitions.emplace_back( std::move( definition ) );
                AcceptComma();
            }
            Advance();
            return true;
        }

        bool ParseMaterial( CustomMaterialDefinition& definition ) {
            bool sceneSpecified = false;
            if ( !Expect( TokenKind::ObjectOpen, "expected a material object" ) ) return false;
            while ( m_Token.kind != TokenKind::ObjectClose ) {
                if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in material object" );
                std::string key;
                if ( !ReadText( key, "expected a material property name" ) || !Expect( TokenKind::Colon, "expected ':' after material property" ) )
                    return false;
                key = NormalizeCustomMaterialName( key );

                if ( key == "name" ) {
                    if ( !ReadText( definition.name, "expected a material name" ) ) return false;
                } else if ( key == "vs" ) {
                    if ( !ReadText( definition.vertexShader, "expected a vertex-shader include path" ) ) return false;
                } else if ( key == "ps" ) {
                    if ( !ReadText( definition.pixelShader, "expected a pixel-shader include path" ) ) return false;
                } else if ( key == "scene_sampling" || key == "scene" ) {
                    // DE: scene is the original spelling. Never let key order decide the result.
                    if ( sceneSpecified ) return Fail( "duplicate scene_sampling option (including scene)" );
                    sceneSpecified = true;
                    std::string value;
                    if ( !ReadText( value, "expected true or false for 'scene_sampling'" ) ) return false;
                    if ( value != "true" && value != "false" ) return Fail( "expected true or false for 'scene_sampling'" );
                    definition.DE_Scene = value == "true";
                } else if ( key == "ps_params" ) {
                    if ( !ParseFloatArray( definition.pixelShaderParameters ) ) return false;
                } else if ( key == "textures" ) {
                    if ( !ParseStringArray( definition.textures ) ) return false;
                } else if ( !SkipValue() ) {
                    return false;
                }
                AcceptComma();
            }
            Advance();
            return true;
        }

        bool ParseFloatArray( std::vector<float>& values ) {
            if ( !Expect( TokenKind::ArrayOpen, "expected an array of pixel-shader parameters" ) ) return false;
            while ( m_Token.kind != TokenKind::ArrayClose ) {
                if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in parameter array" );
                if ( m_Token.kind != TokenKind::Text ) return Fail( "expected a number in pixel-shader parameters" );
                char* end = nullptr;
                const float value = std::strtof( m_Token.text.c_str(), &end );
                if ( end == m_Token.text.c_str() || *end != '\0' )
                    return Fail( "invalid pixel-shader parameter '" + m_Token.text + "'" );
                values.push_back( value );
                Advance();
                AcceptComma();
            }
            Advance();
            return true;
        }

        bool ParseStringArray( std::vector<std::string>& values ) {
            if ( !Expect( TokenKind::ArrayOpen, "expected an array of texture names" ) ) return false;
            while ( m_Token.kind != TokenKind::ArrayClose ) {
                if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in texture array" );
                std::string value;
                if ( !ReadText( value, "expected a texture name" ) ) return false;
                values.emplace_back( std::move( value ) );
                AcceptComma();
            }
            Advance();
            return true;
        }

        bool SkipValue() {
            if ( m_Token.kind == TokenKind::ObjectOpen ) {
                Advance();
                while ( m_Token.kind != TokenKind::ObjectClose ) {
                    if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in object" );
                    std::string ignored;
                    if ( !ReadText( ignored, "expected an object property" ) || !Expect( TokenKind::Colon, "expected ':' in object" ) || !SkipValue() )
                        return false;
                    AcceptComma();
                }
                Advance();
                return true;
            }
            if ( m_Token.kind == TokenKind::ArrayOpen ) {
                Advance();
                while ( m_Token.kind != TokenKind::ArrayClose ) {
                    if ( m_Token.kind == TokenKind::End ) return Fail( "unexpected end of file in array" );
                    if ( !SkipValue() ) return false;
                    AcceptComma();
                }
                Advance();
                return true;
            }
            if ( m_Token.kind != TokenKind::Text ) return Fail( "expected a value" );
            Advance();
            return true;
        }

        bool ReadText( std::string& value, const char* message ) {
            if ( m_Token.kind != TokenKind::Text ) return Fail( message );
            value = m_Token.text;
            Advance();
            return true;
        }

        bool Expect( TokenKind kind, const char* message ) {
            if ( m_Token.kind != kind ) return Fail( message );
            Advance();
            return true;
        }

        void AcceptComma() {
            if ( m_Token.kind == TokenKind::Comma ) Advance();
        }

        void Advance() { m_Token = m_Tokenizer.Next(); }

        bool Fail( std::string message ) {
            if ( m_Error.empty() )
                m_Error = std::move( message ) + " at byte " + std::to_string( m_Token.offset );
            return false;
        }

        Tokenizer m_Tokenizer;
        Token m_Token;
        std::string m_Error;
    };
}

bool LoadCustomMaterialDefinitions( const std::string& path,
    std::vector<CustomMaterialDefinition>& definitions, std::string& error ) {
    std::ifstream file( path, std::ios::binary );
    if ( !file ) {
        error = "could not open file";
        return false;
    }

    std::string source{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
    std::vector<CustomMaterialDefinition> parsed;
    Parser parser( source );
    if ( !parser.Parse( parsed ) ) {
        error = parser.Error();
        return false;
    }

    definitions = std::move( parsed );
    error.clear();
    return true;
}

std::string NormalizeCustomMaterialName( std::string_view name ) {
    std::string normalized;
    normalized.reserve( name.size() );
    for ( unsigned char ch : name ) normalized.push_back( static_cast<char>( std::tolower( ch ) ) );
    return normalized;
}
