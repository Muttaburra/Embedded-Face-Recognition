#include "face/face_matcher.h"

#include <algorithm>
#include <cmath>

float FaceMatcher::CosineSimilarity(const std::vector<float>& a,
                                    const std::vector<float>& b)
{
    if (a.size() != b.size() || a.empty())
        return -1.f;

    double dot = 0.0;
    double norm_a = 0.0;
    double norm_b = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        dot += (double)a[i] * b[i];
        norm_a += (double)a[i] * a[i];
        norm_b += (double)b[i] * b[i];
    }
    if (norm_a <= 1e-12 || norm_b <= 1e-12)
        return -1.f;
    return (float)(dot / (std::sqrt(norm_a) * std::sqrt(norm_b)));
}

FaceMatchResult FaceMatcher::Match(const FaceDatabase& database,
                                   const std::vector<float>& embedding,
                                   float threshold,
                                   float minimum_margin)
{
    FaceMatchResult result;
    result.known = false;
    result.best_similarity = -1.f;
    result.second_similarity = -1.f;
    result.margin = 0.f;

    struct PersonScore
    {
        std::string name;
        float score;
    };
    std::vector<PersonScore> scores;
    const std::vector<FacePerson>& persons = database.Persons();
    scores.reserve(persons.size());

    for (size_t i = 0; i < persons.size(); ++i)
    {
        const FacePerson& person = persons[i];
        float best = -1.f;
        for (size_t j = 0; j < person.embeddings.size(); ++j)
        {
            float score = CosineSimilarity(embedding,
                                           person.embeddings[j]);
            if (score > best)
                best = score;
        }
        if (best >= 0.f)
        {
            PersonScore item;
            item.name = person.name;
            item.score = best;
            scores.push_back(item);
        }
    }

    if (scores.empty())
        return result;

    std::sort(scores.begin(), scores.end(),
              [](const PersonScore& a, const PersonScore& b) {
                  return a.score > b.score;
              });
    result.best_similarity = scores[0].score;
    result.second_similarity =
        scores.size() > 1 ? scores[1].score : 0.f;
    result.margin = result.best_similarity - result.second_similarity;
    if (result.best_similarity >= threshold &&
        (scores.size() == 1 || result.margin >= minimum_margin))
    {
        result.known = true;
        result.name = scores[0].name;
    }
    return result;
}
